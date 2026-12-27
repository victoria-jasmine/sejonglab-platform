import React, {useCallback, useEffect, useRef, useState} from 'react';

import {getSerialBus} from './serial-bus.js';
import styles from './sejong-serial.css';

/**
 * Serial send/receive panel shown under the stage, like LukitBlock.
 * Uses the same serial bus singleton as the Arduino extension blocks.
 */
const SerialPanel = () => {
    const bus = getSerialBus();
    const [connected, setConnected] = useState(bus.isConnected());
    const [lines, setLines] = useState(bus.lines);
    const [text, setText] = useState('');
    const outputRef = useRef(null);

    useEffect(() => bus.subscribe(() => {
        setConnected(bus.isConnected());
        setLines([...bus.lines]);
    }), [bus]);

    useEffect(() => {
        const el = outputRef.current;
        if (el) el.scrollTop = el.scrollHeight;
    }, [lines]);

    const handleSend = useCallback(() => {
        const line = text.trim();
        if (!line) return;
        bus.send(line, {force: true});
        setText('');
    }, [bus, text]);

    const handleKeyDown = useCallback(event => {
        if (event.key === 'Enter') handleSend();
    }, [handleSend]);

    const handleChange = useCallback(event => setText(event.target.value), []);
    const handleClear = useCallback(() => bus.clearLines(), [bus]);

    return (
        <div className={styles.serialPanel}>
            <div className={styles.serialRow}>
                <span className={styles.serialLabel}>{'시리얼 송신'}</span>
                <input
                    className={styles.serialInput}
                    placeholder="프로그램에 보낼 값"
                    value={text}
                    onChange={handleChange}
                    onKeyDown={handleKeyDown}
                />
                <button
                    className={styles.serialSendButton}
                    disabled={!connected}
                    onClick={handleSend}
                >
                    {'보내기'}
                </button>
            </div>
            <div className={styles.serialRow}>
                <span className={styles.serialLabel}>{'시리얼 수신'}</span>
                <button
                    className={styles.serialClearButton}
                    onClick={handleClear}
                >
                    {'지우기'}
                </button>
            </div>
            <div
                className={styles.serialOutput}
                ref={outputRef}
            >
                {lines.length ? lines.join('\n') : ' '}
            </div>
        </div>
    );
};

export default SerialPanel;
