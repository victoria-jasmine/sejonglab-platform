import React, {useCallback, useEffect, useState} from 'react';
import PropTypes from 'prop-types';

import {getSerialBus} from './serial-bus.js';
import {generateSketch} from './block-codegen.js';
import {generateProgram} from './block-program.js';
import {generateMicrobitPython} from './block-microbit-python.js';
import {buildMicrobitHex} from './microbit-hex.js';
import styles from './sejong-serial.css';

const downloadText = (filename, text) => {
    const blob = new Blob([text], {type: 'text/plain;charset=utf-8'});
    const url = URL.createObjectURL(blob);
    const link = document.createElement('a');
    link.href = url;
    link.download = filename;
    link.click();
    URL.revokeObjectURL(url);
};

/**
 * Upload mode panel: converts the current blocks to an Arduino sketch.
 * In upload mode realtime block sends are blocked on the serial bus.
 */
const UploadPanel = ({vm}) => {
    const bus = getSerialBus();
    const [visible, setVisible] = useState(bus.showUpload && bus.mode === 'upload');
    const [sketch, setSketch] = useState('');
    const [status, setStatus] = useState('');

    const regenerate = useCallback(() => {
        setSketch(generateSketch(vm));
    }, [vm]);

    useEffect(() => bus.subscribe(() => {
        const show = bus.showUpload && bus.mode === 'upload';
        setVisible(show);
        if (show) regenerate();
    }), [bus, regenerate]);

    const handleClose = useCallback(() => bus.setShowUpload(false), [bus]);
    const handleDownload = useCallback(() => {
        downloadText('sejonglab_upload.ino', sketch);
        setStatus('.ino 파일을 다운로드했어요. Arduino IDE에서 보드를 선택해 업로드하세요.');
    }, [sketch]);
    const handleCopy = useCallback(async () => {
        try {
            await navigator.clipboard.writeText(sketch);
            setStatus('스케치를 복사했어요.');
        } catch {
            setStatus('복사에 실패했어요. 코드를 직접 선택해 복사하세요.');
        }
    }, [sketch]);
    const handleEdit = useCallback(event => setSketch(event.target.value), []);

    const [downloading, setDownloading] = useState(false);
    const handleDownloadToDevice = useCallback(async () => {
        // micro:bit V2: convert blocks to MicroPython, inject it into
        // the MicroPython base hex, and download the .hex for copying
        // to the MICROBIT drive (the drive ignores bare .py files).
        const microbit = generateMicrobitPython(vm);
        if (microbit) {
            try {
                const hex = await buildMicrobitHex(microbit.code);
                downloadText('sejonglab-program.hex', hex);
                const unsupportedText = microbit.unsupported.length ?
                    ` 미지원 블록은 주석으로 표시됐어요: ${microbit.unsupported.join(', ')}` : '';
                setStatus('마이크로비트 V2 프로그램 sejonglab-program.hex를 내려받았어요. ' +
                    '마이크로비트를 USB로 연결하면 나타나는 MICROBIT 드라이브에 복사하면 ' +
                    '노란 불이 깜빡인 뒤 자동으로 실행돼요. 이 프로그램을 복사하면 실시간 ' +
                    '펌웨어가 교체되므로, 실시간 모드를 다시 쓰려면 펌웨어 업로드에서 ' +
                    `sejonglab-microbit.hex를 다시 복사해 주세요.${unsupportedText}`);
            } catch (error) {
                setStatus(`마이크로비트 프로그램 파일 만들기에 실패했어요: ${(error && error.message) || error}`);
            }
            return;
        }
        const {lines, unsupported} = generateProgram(vm);
        if (!lines.length) {
            setStatus('다운로드할 블록이 없어요. 보드 "시작 시 (업로드 모드)" 블록 아래에 장치 블록을 배치해 주세요.');
            return;
        }
        if (!bus.isConnected()) {
            setStatus('장치가 연결되지 않았어요. 먼저 "장치 추가"로 보드를 연결해 주세요.');
            return;
        }
        const totalBytes = lines.join('\n').length;
        setDownloading(true);
        try {
            await bus.send(`PROG_BEGIN:${lines.length}:${totalBytes}`, {force: true});
            for (let i = 0; i < lines.length; i++) {
                // Sequential sends keep the board receive buffer from overflowing.
                await bus.send(`PROG_LINE:${i}:${lines[i]}`, {force: true});
                setStatus(`장치에 다운로드 중… ${Math.round(((i + 1) / lines.length) * 100)}%`);
            }
            // Register the reply wait before sending PROG_END so the saved
            // confirmation cannot be missed.
            const savedReply = bus.waitForLine(
                line => line.startsWith('SENSOR:PROG_SAVED:'), 4000);
            await bus.send('PROG_END', {force: true});
            const saved = Boolean(await savedReply);
            const unsupportedText = unsupported.length ?
                ` 미지원 블록은 제외됐어요: ${unsupported.join(', ')}` : '';
            const sizeText = totalBytes > 400 ?
                ' 우노는 저장 공간이 약 400바이트라 프로그램이 잘릴 수 있어요.' : '';
            setStatus(saved ?
                `다운로드 완료! 전원을 켜면 저장된 프로그램이 자동으로 실행돼요.${unsupportedText}${sizeText}` :
                `전송은 끝났지만 장치 확인 응답이 없어요. 펌웨어를 최신으로 올렸는지 확인해 주세요.${unsupportedText}`);
        } catch (error) {
            setStatus(`다운로드에 실패했어요: ${(error && error.message) || error}`);
        } finally {
            setDownloading(false);
        }
    }, [bus, vm]);

    const handleStopProgram = useCallback(async () => {
        await bus.send('PROG_STOP', {force: true});
        setStatus('저장 프로그램 실행을 중단했어요.');
    }, [bus]);
    const handleClearProgram = useCallback(async () => {
        await bus.send('PROG_CLEAR', {force: true});
        setStatus('저장된 프로그램을 삭제했어요.');
    }, [bus]);

    if (!visible) return null;

    return (
        <div className={styles.overlayPanel}>
            <div className={styles.overlayHeader}>
                <strong>{'업로드 모드 — 블록을 스케치로 변환'}</strong>
                <button
                    className={styles.serialClearButton}
                    onClick={handleClose}
                >
                    {'닫기'}
                </button>
            </div>
            <div className={styles.hintText}>
                {'실시간 모드에서는 깃발을 클릭했을 때 블록 아래 장치 블록이 바로 실행돼요. ' +
                    '업로드 모드에서는 보드 "시작 시 (업로드 모드)" 블록이 진입점이며, ' +
                    '"장치에 다운로드"를 누르면 그 아래 프로그램이 보드에 저장돼 전원을 켤 때 자동으로 실행됩니다. ' +
                    '아래 스케치를 .ino로 내려받아 Arduino IDE에서 업로드하는 방법도 그대로 쓸 수 있어요.'}
            </div>
            <div className={styles.serialRow}>
                <button
                    className={styles.serialSendButton}
                    onClick={handleDownloadToDevice}
                    disabled={downloading}
                >
                    {downloading ? '다운로드 중…' : '장치에 다운로드'}
                </button>
                <button
                    className={styles.serialClearButton}
                    onClick={handleStopProgram}
                >
                    {'프로그램 중단'}
                </button>
                <button
                    className={styles.serialClearButton}
                    onClick={handleClearProgram}
                >
                    {'저장 프로그램 삭제'}
                </button>
            </div>
            <textarea
                className={styles.codeEditor}
                spellCheck={false}
                value={sketch}
                onChange={handleEdit}
            />
            <div className={styles.serialRow}>
                <button
                    className={styles.serialSendButton}
                    onClick={handleDownload}
                >
                    {'.ino 다운로드'}
                </button>
                <button
                    className={styles.serialClearButton}
                    onClick={regenerate}
                >
                    {'블록에서 다시 변환'}
                </button>
                <button
                    className={styles.serialClearButton}
                    onClick={handleCopy}
                >
                    {'복사'}
                </button>
            </div>
            {status ? <div className={styles.hintText}>{status}</div> : null}
        </div>
    );
};

UploadPanel.propTypes = {
    vm: PropTypes.shape({
        runtime: PropTypes.object
    })
};

export default UploadPanel;
