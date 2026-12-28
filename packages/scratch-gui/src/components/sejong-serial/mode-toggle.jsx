import React, {useCallback, useEffect, useState} from 'react';
import classNames from 'classnames';

import {getSerialBus} from './serial-bus.js';
import styles from './sejong-serial.css';

/**
 * Menu-bar toggles: realtime/upload mode and block/text coding.
 * State lives on the serial bus singleton so blocks, panels and the
 * menu bar all observe the same mode.
 */
const ModeToggle = () => {
    const bus = getSerialBus();
    const [mode, setMode] = useState(bus.mode);
    const [showText, setShowText] = useState(bus.showText);

    useEffect(() => bus.subscribe(() => {
        setMode(bus.mode);
        setShowText(bus.showText);
    }), [bus]);

    const handleRealtime = useCallback(() => bus.setMode('realtime'), [bus]);
    const handleUpload = useCallback(() => bus.setMode('upload'), [bus]);
    const handleText = useCallback(() => bus.setShowText(!bus.showText), [bus]);

    return (
        <span className={styles.toggleGroup}>
            <button
                className={classNames(styles.toggleButton, {[styles.toggleActive]: mode === 'realtime'})}
                onClick={handleRealtime}
                title="깃발을 클릭했을 때 블록으로 보드를 바로 실행"
            >
                {'실시간 모드'}
            </button>
            <button
                className={classNames(styles.toggleButton, {[styles.toggleActive]: mode === 'upload'})}
                onClick={handleUpload}
                title="보드 시작 시 (업로드 모드) 블록 아래 프로그램을 보드에 저장"
            >
                {'업로드 모드'}
            </button>
            <button
                className={classNames(styles.toggleButton, {[styles.toggleActive]: showText})}
                onClick={handleText}
                title="Python / C++ 텍스트 코딩"
            >
                {'텍스트 코딩'}
            </button>
        </span>
    );
};

export default ModeToggle;
