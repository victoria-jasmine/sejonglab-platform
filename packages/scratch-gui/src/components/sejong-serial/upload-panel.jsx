import React, {useCallback, useEffect, useState} from 'react';
import PropTypes from 'prop-types';

import {getSerialBus} from './serial-bus.js';
import {generateSketch} from './block-codegen.js';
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
                {'업로드 모드에서는 블록을 실행해도 보드로 실시간 전송되지 않아요. ' +
                    '아래 스케치를 .ino로 내려받아 Arduino IDE에서 업로드하면 보드가 단독으로 실행합니다. ' +
                    '미지원 블록은 주석으로 표시됩니다.'}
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
