import React, {useCallback, useState} from 'react';
import classNames from 'classnames';

import {getSerialBus} from './serial-bus.js';
import {flashUnoFirmware, parseIntelHex} from './stk500.js';
import {flashEsp32Firmware} from './esp32-flash.js';
import {buildMicrobitHex} from './microbit-hex.js';
import styles from './sejong-serial.css';

const base64ToBytes = base64 => {
    const binary = atob(base64);
    const bytes = new Uint8Array(binary.length);
    for (let i = 0; i < binary.length; i++) bytes[i] = binary.charCodeAt(i);
    return bytes;
};

// Large firmware modules (K10, basic ESP32) are split into chunk files
// below 1 MB each; the base module is a manifest naming the chunk count.
// Load every chunk and concatenate its fragments per flash address.
const joinFirmwareChunks = chunkModules => {
    const imagesByAddress = new Map();
    for (const chunkModule of chunkModules) {
        for (const fragment of chunkModule.default || chunkModule) {
            const image = imagesByAddress.get(fragment.address);
            if (image) {
                image.data += fragment.data;
            } else {
                imagesByAddress.set(fragment.address, {
                    address: fragment.address,
                    data: fragment.data
                });
            }
        }
    }
    return {images: [...imagesByAddress.values()]};
};

const loadK10Firmware = async () => {
    const manifestModule = await import('./firmware/k10-firmware.js');
    const {chunkCount} = manifestModule.default || manifestModule;
    const chunkModules = await Promise.all(
        Array.from({length: chunkCount}, (_, index) =>
            import(`./firmware/k10-firmware-${index + 1}.js`))
    );
    return joinFirmwareChunks(chunkModules);
};

const loadEsp32Firmware = async () => {
    const manifestModule = await import('./firmware/esp32-firmware.js');
    const {chunkCount} = manifestModule.default || manifestModule;
    const chunkModules = await Promise.all(
        Array.from({length: chunkCount}, (_, index) =>
            import(`./firmware/esp32-firmware-${index + 1}.js`))
    );
    return joinFirmwareChunks(chunkModules);
};

/**
 * Menu-bar button + overlay panel for one-click firmware upload.
 * Students pick their board, choose the USB port, and the matching
 * SejongLab firmware is flashed from the browser (STK500 for Uno,
 * esptool-js for ESP32-S3) without Arduino IDE.
 */
const FirmwarePanel = () => {
    const bus = getSerialBus();
    const [open, setOpen] = useState(false);
    const [board, setBoard] = useState('uno');
    const [status, setStatus] = useState('idle'); // idle | flashing | done | error
    const [progress, setProgress] = useState(0);
    const [message, setMessage] = useState('');

    const flashUno = useCallback(async port => {
        const firmwareModule = await import('./firmware/uno-firmware.js');
        const firmware = firmwareModule.default || firmwareModule;
        const image = parseIntelHex(firmware.hex);
        await port.open({baudRate: 115200});
        try {
            await flashUnoFirmware(port, image, (done, total) => {
                setProgress(Math.round((done / total) * 100));
            });
        } finally {
            try {
                await port.close();
            } catch {
                // Port already closed.
            }
        }
    }, []);

    const flashEsp32 = useCallback(async (port, variant) => {
        let firmware;
        if (variant === 'k10') {
            firmware = await loadK10Firmware();
        } else if (variant === 'esp32') {
            firmware = await loadEsp32Firmware();
        } else {
            const firmwareModule = variant === 'xiao-sense' ?
                await import('./firmware/xiao-sense-firmware.js') :
                (variant === 'esp32s3cam' ?
                    await import('./firmware/esp32s3cam-firmware.js') :
                    await import('./firmware/esp32s3-firmware.js'));
            firmware = firmwareModule.default || firmwareModule;
        }
        const fileArray = firmware.images.map(image => ({
            data: base64ToBytes(image.data),
            address: image.address
        }));
        const totalBytes = fileArray.reduce((sum, file) => sum + file.data.length, 0);
        const writtenByFile = fileArray.map(() => 0);
        const result = await flashEsp32Firmware(port, fileArray, {
            onProgress: (fileIndex, written, total) => {
                // esptool-js reports compressed bytes, so scale each
                // file's fraction by its uncompressed size.
                writtenByFile[fileIndex] = total > 0 ?
                    (written / total) * fileArray[fileIndex].data.length : 0;
                const writtenTotal = writtenByFile.reduce((sum, value) => sum + value, 0);
                setProgress(Math.min(100, Math.round((writtenTotal / totalBytes) * 100)));
            }
        });
        return result;
    }, []);

    const handleFlash = useCallback(async () => {
        if (!navigator.serial) {
            setStatus('error');
            setMessage('이 브라우저는 웹 시리얼을 지원하지 않아요. PC의 Chrome 또는 Edge에서 열어 주세요.');
            return;
        }
        setStatus('flashing');
        setProgress(0);
        setMessage('보드 포트를 선택해 주세요…');
        try {
            // The serial bus read loop would fight the flasher for bytes.
            if (bus.isConnected()) await bus.disconnect();
            const port = await navigator.serial.requestPort();
            setMessage('펌웨어를 올리는 중이에요. USB 케이블을 뽑지 마세요…');
            if (board === 'uno') {
                await flashUno(port);
                setMessage('아두이노 우노 펌웨어 업로드 완료! 이제 "장치 추가"로 연결해 보세요.');
            } else {
                const {chip, resetOk} = await flashEsp32(port, board);
                const boardName = board === 'esp32' ? '기본 ESP32' :
                    (board === 'k10' ? 'UNIHIKER K10' :
                        (board === 'xiao-sense' ? 'XIAO ESP32S3 Sense' :
                            (board === 'esp32s3cam' ? 'ESP32-S3 카메라 보드' : 'ESP32-S3')));
                const resetHint = resetOk ? '' :
                    ' 보드가 자동으로 다시 시작되지 않으면 리셋(EN) 버튼을 누르거나 USB를 뽑았다 다시 꽂아 주세요.';
                setMessage(`${boardName} 펌웨어 업로드 완료! (${chip})${resetHint} 이제 "장치 추가"로 연결해 보세요.`);
            }
            setProgress(100);
            setStatus('done');
        } catch (error) {
            setStatus('error');
            if (error && error.name === 'NotFoundError') {
                setMessage('포트를 선택하지 않았어요. 보드를 USB로 연결한 뒤 다시 시도해 주세요. ' +
                    '포트가 보이지 않으면 USB 드라이버(CH340/CP210x) 설치가 필요할 수 있어요.');
            } else {
                const bootHint = board === 'uno' ? '' :
                    ' ESP32 계열은 BOOT 버튼을 누른 채로 업로드를 시작해야 할 때가 있어요.';
                setMessage(`업로드에 실패했어요: ${(error && error.message) || error} ` +
                    `보드 종류와 포트를 확인하고 다시 시도해 주세요.${bootHint}`);
            }
        }
    }, [board, bus, flashEsp32, flashUno]);

    const flashing = status === 'flashing';

    const handleToggle = useCallback(() => setOpen(prev => !prev), []);
    const handleClose = useCallback(() => setOpen(false), []);
    const handleSelectUno = useCallback(() => setBoard('uno'), []);
    const handleSelectEsp32Basic = useCallback(() => setBoard('esp32'), []);
    const handleSelectEsp32 = useCallback(() => setBoard('esp32s3'), []);
    const handleSelectK10 = useCallback(() => setBoard('k10'), []);
    const handleSelectEsp32Cam = useCallback(() => setBoard('esp32s3cam'), []);
    const handleSelectXiaoSense = useCallback(() => setBoard('xiao-sense'), []);
    const handleSelectMicrobit = useCallback(() => setBoard('microbit'), []);

    const handleDownloadMicrobit = useCallback(async () => {
        // The MICROBIT drive only accepts .hex files, so the firmware
        // script is injected into the MicroPython V2 base hex and the
        // student copies the resulting .hex (a bare main.py copy does
        // nothing on a stock board).
        try {
            const firmwareModule = await import('./firmware/microbit-firmware.js');
            const firmware = firmwareModule.default || firmwareModule;
            const hex = await buildMicrobitHex(firmware.source);
            const blob = new Blob([hex], {type: 'text/plain'});
            const url = URL.createObjectURL(blob);
            const link = document.createElement('a');
            link.href = url;
            link.download = 'sejonglab-microbit.hex';
            link.click();
            URL.revokeObjectURL(url);
            setStatus('done');
            setProgress(100);
            setMessage('sejonglab-microbit.hex 파일을 내려받았어요. ' +
                'MICROBIT 드라이브에 복사하면 노란 불이 깜빡이며 설치돼요. ' +
                '끝나면 "장치 추가"로 연결해 보세요.');
        } catch (error) {
            setStatus('error');
            setMessage(`마이크로비트 펌웨어 파일 만들기에 실패했어요: ${(error && error.message) || error}`);
        }
    }, []);

    return (
        <span>
            <button
                className={styles.deviceButton}
                onClick={handleToggle}
                title="Arduino IDE 없이 보드에 세종랩 펌웨어 올리기"
            >
                {'펌웨어 업로드'}
            </button>
            {open && (
                <div className={styles.overlayPanel}>
                    <div className={styles.overlayHeader}>
                        <strong>{'펌웨어 업로드'}</strong>
                        <button
                            className={styles.serialClearButton}
                            onClick={handleClose}
                            disabled={flashing}
                        >
                            {'닫기'}
                        </button>
                    </div>
                    <p className={styles.hintText}>
                        {'처음 사용하는 보드는 세종랩 펌웨어를 먼저 올려야 블록으로 제어할 수 있어요. ' +
                            'Arduino IDE 없이 여기서 바로 올릴 수 있습니다.'}
                    </p>
                    <div className={styles.serialRow}>
                        <span className={styles.serialLabel}>{'보드 선택'}</span>
                        <label className={styles.checkLabel}>
                            <input
                                type="radio"
                                name="sejong-firmware-board"
                                checked={board === 'uno'}
                                onChange={handleSelectUno}
                                disabled={flashing}
                            />
                            {'아두이노 우노'}
                        </label>
                        <label className={styles.checkLabel}>
                            <input
                                type="radio"
                                name="sejong-firmware-board"
                                checked={board === 'esp32'}
                                onChange={handleSelectEsp32Basic}
                                disabled={flashing}
                            />
                            {'기본 ESP32'}
                        </label>
                        <label className={styles.checkLabel}>
                            <input
                                type="radio"
                                name="sejong-firmware-board"
                                checked={board === 'esp32s3'}
                                onChange={handleSelectEsp32}
                                disabled={flashing}
                            />
                            {'ESP32-S3'}
                        </label>
                        <label className={styles.checkLabel}>
                            <input
                                type="radio"
                                name="sejong-firmware-board"
                                checked={board === 'k10'}
                                onChange={handleSelectK10}
                                disabled={flashing}
                            />
                            {'UNIHIKER K10'}
                        </label>
                        <label className={styles.checkLabel}>
                            <input
                                type="radio"
                                name="sejong-firmware-board"
                                checked={board === 'esp32s3cam'}
                                onChange={handleSelectEsp32Cam}
                                disabled={flashing}
                            />
                            {'ESP32-S3 카메라 보드'}
                        </label>
                        <label className={styles.checkLabel}>
                            <input
                                type="radio"
                                name="sejong-firmware-board"
                                checked={board === 'xiao-sense'}
                                onChange={handleSelectXiaoSense}
                                disabled={flashing}
                            />
                            {'XIAO ESP32S3 Sense (카메라)'}
                        </label>
                        <label className={styles.checkLabel}>
                            <input
                                type="radio"
                                name="sejong-firmware-board"
                                checked={board === 'microbit'}
                                onChange={handleSelectMicrobit}
                                disabled={flashing}
                            />
                            {'마이크로비트'}
                        </label>
                    </div>
                    {board === 'microbit' ? (
                        <ol className={styles.firmwareSteps}>
                            <li>{'마이크로비트 V2를 USB 케이블로 PC에 연결해요. MICROBIT 드라이브가 나타나요.'}</li>
                            <li>{'아래 버튼으로 sejonglab-microbit.hex 파일을 내려받아요.'}</li>
                            <li>{'내려받은 .hex 파일을 MICROBIT 드라이브에 복사해요. ' +
                                '노란 불이 깜빡이다 멈추면 설치 완료예요. (main.py 파일은 복사해도 동작하지 않아요)'}</li>
                            <li>{'"장치 추가" 버튼으로 마이크로비트 포트를 골라 연결해요. ' +
                                '시리얼 수신에 READY가 보이면 실시간 모드를 쓸 수 있어요.'}</li>
                            <li>{'업로드 모드 프로그램(sejonglab-program.hex)을 복사하면 이 실시간 ' +
                                '펌웨어가 그 프로그램으로 교체돼요. 실시간 모드를 다시 쓰려면 ' +
                                'sejonglab-microbit.hex를 다시 복사해야 해요.'}</li>
                        </ol>
                    ) : (
                        <ol className={styles.firmwareSteps}>
                            <li>{'보드를 USB 케이블로 PC에 연결해요.'}</li>
                            <li>{'아래 버튼을 누르고, 포트 선택창에서 보드 포트를 골라요.'}</li>
                            <li>{'업로드가 끝날 때까지 케이블을 뽑지 않아요.'}</li>
                            <li>{'완료되면 "장치 추가" 버튼으로 보드를 연결해요.'}</li>
                        </ol>
                    )}
                    {board === 'esp32' && (
                        <p className={styles.hintText}>
                            {'기본 ESP32 보드는 "세종랩 ESP32" 확장 블록을 사용해요. ' +
                                '네오픽셀·조도·온습도·OLED·터치·컬러 센서와 블루투스가 동작합니다. ' +
                                '터치 모듈(TTP224)은 VCC를 3.3V에, OUT1~OUT4를 GPIO33/32/35/34에 연결해요. ' +
                                '보드에 따라 BOOT 버튼을 누른 채로 업로드를 시작해야 할 수 있어요.'}
                        </p>
                    )}
                    {(board === 'esp32s3' || board === 'k10' || board === 'esp32s3cam' ||
                        board === 'xiao-sense') && (
                        <p className={styles.hintText}>
                            {'블록 확장은 "세종랩 ESP32-S3" 하나로 공용하고, 펌웨어만 보드별로 골라 올립니다. ' +
                                '일반 ESP32-S3는 그대로 두고, UNIHIKER K10은 화면·센서·스피커가 동작하는 전용 펌웨어를, ' +
                                'XIAO ESP32S3 Sense는 카메라·마이크 소리 레벨·내장 LED가 동작하는 전용 펌웨어를, ' +
                                '카메라 보드는 대표 핀맵(ESP32-S3-CAM 계열) 펌웨어를 사용해요. ' +
                                '카메라 핀이 다른 보드는 동작하지 않을 수 있습니다. ' +
                                '보드에 따라 BOOT 버튼을 누른 채로 업로드를 시작해야 할 수 있어요.'}
                        </p>
                    )}
                    <p className={styles.hintText}>
                        {'포트가 보이지 않으면 USB 드라이버(CH340 또는 CP210x) 설치가 필요할 수 있어요. ' +
                            '업로드 중에는 기존 보드 연결이 자동으로 끊어집니다.'}
                    </p>
                    <div className={styles.serialRow}>
                        <button
                            className={styles.serialSendButton}
                            onClick={board === 'microbit' ? handleDownloadMicrobit : handleFlash}
                            disabled={flashing}
                        >
                            {board === 'microbit' ?
                                '마이크로비트 펌웨어 파일 내려받기' :
                                (flashing ? '업로드 중…' : '펌웨어 업로드 시작')}
                        </button>
                        {status !== 'idle' && (
                            <span className={styles.firmwareProgressLabel}>{`${progress}%`}</span>
                        )}
                    </div>
                    {status !== 'idle' && (
                        <div className={styles.firmwareProgressTrack}>
                            <div
                                className={classNames(styles.firmwareProgressBar, {
                                    [styles.firmwareProgressError]: status === 'error'
                                })}
                                style={{width: `${progress}%`}}
                            />
                        </div>
                    )}
                    {message && <p className={styles.hintText}>{message}</p>}
                </div>
            )}
        </span>
    );
};

export default FirmwarePanel;
