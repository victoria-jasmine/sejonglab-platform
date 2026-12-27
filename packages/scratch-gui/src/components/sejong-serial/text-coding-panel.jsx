import React, {useCallback, useEffect, useRef, useState} from 'react';
import classNames from 'classnames';

import {getSerialBus} from './serial-bus.js';
import styles from './sejong-serial.css';

const PYTHON_EXAMPLE = [
    '# 세종랩 Python 예제 (실시간 전송)',
    'print("hello sejonglab")',
    'for i in range(3):',
    '    print(i)'
].join('\n');

const CPP_EXAMPLE = [
    '// 세종랩 C++ 예제 (Arduino 스케치)',
    'void setup() {',
    '    pinMode(6, OUTPUT);',
    '}',
    '',
    'void loop() {',
    '    digitalWrite(6, HIGH);',
    '    delay(500);',
    '    digitalWrite(6, LOW);',
    '    delay(500);',
    '}'
].join('\n');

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
 * Text coding panel: Python (realtime transfer to the connected board)
 * and C++ (Arduino sketch edit + .ino download; no in-browser compile).
 */
const TextCodingPanel = () => {
    const bus = getSerialBus();
    const [visible, setVisible] = useState(bus.showText);
    const [connected, setConnected] = useState(bus.isConnected());
    const [lines, setLines] = useState(bus.lines);
    const [language, setLanguage] = useState('python');
    const [code, setCode] = useState({python: PYTHON_EXAMPLE, cpp: CPP_EXAMPLE});
    const [repl, setRepl] = useState(false);
    const [status, setStatus] = useState('');
    const outputRef = useRef(null);

    useEffect(() => bus.subscribe(() => {
        setVisible(bus.showText);
        setConnected(bus.isConnected());
        setLines([...bus.lines]);
    }), [bus]);

    useEffect(() => {
        const el = outputRef.current;
        if (el) el.scrollTop = el.scrollHeight;
    }, [lines, visible]);

    const handleLanguage = useCallback(event => setLanguage(event.target.value), []);
    const handleCode = useCallback(event => {
        const value = event.target.value;
        setCode(prev => ({...prev, [language]: value}));
    }, [language]);
    const handleRepl = useCallback(event => setRepl(event.target.checked), []);
    const handleClose = useCallback(() => bus.setShowText(false), [bus]);

    const handleSendPython = useCallback(async () => {
        if (!bus.isConnected()) {
            setStatus('먼저 장치를 연결하세요.');
            return;
        }
        const source = code.python;
        if (repl) {
            // MicroPython REPL: paste mode (Ctrl-E ... Ctrl-D)
            await bus.sendRaw(`\x05${source}\n\x04`, {force: true});
            setStatus('MicroPython REPL로 전송했어요.');
        } else {
            await bus.send('PY_BEGIN', {force: true});
            for (const line of source.split('\n')) {
                await bus.send(`PY:${line}`, {force: true});
            }
            await bus.send('PY_END', {force: true});
            setStatus('Python 코드를 보드로 전송했어요. 응답은 아래 수신 영역에서 확인하세요.');
        }
    }, [bus, code.python, repl]);

    const handleDownload = useCallback(() => {
        downloadText('sejonglab_sketch.ino', code.cpp);
        setStatus('.ino 파일을 다운로드했어요. Arduino IDE에서 열어 업로드하세요.');
    }, [code.cpp]);

    const handleCopy = useCallback(async () => {
        try {
            await navigator.clipboard.writeText(code[language]);
            setStatus('코드를 복사했어요.');
        } catch {
            setStatus('복사에 실패했어요. 코드를 직접 선택해 복사하세요.');
        }
    }, [code, language]);

    if (!visible) return null;

    return (
        <div className={styles.overlayPanel}>
            <div className={styles.overlayHeader}>
                <strong>{'텍스트 코딩'}</strong>
                <select
                    className={styles.languageSelect}
                    value={language}
                    onChange={handleLanguage}
                >
                    <option value="python">{'Python'}</option>
                    <option value="cpp">{'C++'}</option>
                </select>
                <button
                    className={styles.serialClearButton}
                    onClick={handleClose}
                >
                    {'닫기'}
                </button>
            </div>
            <textarea
                className={styles.codeEditor}
                spellCheck={false}
                value={code[language]}
                onChange={handleCode}
            />
            <div className={styles.serialRow}>
                {language === 'python' ? (
                    <>
                        <button
                            className={styles.serialSendButton}
                            disabled={!connected}
                            onClick={handleSendPython}
                        >
                            {'보드로 전송 (실시간)'}
                        </button>
                        <label className={styles.checkLabel}>
                            <input
                                type="checkbox"
                                checked={repl}
                                onChange={handleRepl}
                            />
                            {' MicroPython REPL로 직접 보내기'}
                        </label>
                    </>
                ) : (
                    <>
                        <button
                            className={styles.serialSendButton}
                            onClick={handleDownload}
                        >
                            {'.ino 다운로드'}
                        </button>
                        <span className={styles.hintText}>
                            {'브라우저에서는 C++ 컴파일이 안 돼요. Arduino IDE에서 업로드하세요.'}
                        </span>
                    </>
                )}
                <button
                    className={classNames(styles.serialClearButton)}
                    onClick={handleCopy}
                >
                    {'복사'}
                </button>
            </div>
            {status ? <div className={styles.hintText}>{status}</div> : null}
            <div
                className={styles.serialOutput}
                ref={outputRef}
            >
                {lines.length ? lines.join('\n') : ' '}
            </div>
        </div>
    );
};

export default TextCodingPanel;
