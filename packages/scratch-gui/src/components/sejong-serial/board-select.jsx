import React, {useCallback, useState} from 'react';

import styles from './sejong-serial.css';

// Shared with the ESP32-S3 extension's boardSupport metadata
// (packages/scratch-vm/src/extensions/sejonglab_esp32s3).
const STORAGE_KEY = 'sejonglab.esp32s3.board';

const BOARDS = [
    {value: 'all', label: 'ESP32-S3 전체 블록'},
    {value: 'generic', label: '일반 ESP32-S3'},
    {value: 'k10', label: 'UNIHIKER K10'},
    {value: 'xiao', label: 'XIAO ESP32S3 Sense'},
    {value: 'cam', label: 'ESP32-S3 카메라 보드'}
];

const readBoard = () => {
    try {
        return localStorage.getItem(STORAGE_KEY) || 'all';
    } catch {
        return 'all';
    }
};

/**
 * Menu-bar board selector for the shared ESP32-S3 block set. Choosing a
 * board hides palette blocks that board's firmware cannot run; blocks
 * already in the workspace are left alone. The choice persists in
 * localStorage and the blocks container refreshes the toolbox on the
 * 'sejong-board-change' window event.
 * @returns {React.ReactElement} the board selector
 */
const BoardSelect = () => {
    const [board, setBoard] = useState(readBoard);

    const handleChange = useCallback(event => {
        const value = event.target.value;
        setBoard(value);
        try {
            localStorage.setItem(STORAGE_KEY, value);
        } catch {
            // Storage may be unavailable; filtering still applies this session
            // only if the runtime can read it back, so just notify anyway.
        }
        window.dispatchEvent(new Event('sejong-board-change'));
    }, []);

    return (
        <select
            aria-label="ESP32-S3 보드 선택"
            className={styles.boardSelect}
            title="선택한 보드에서 동작하는 ESP32-S3 블록만 팔레트에 표시"
            value={board}
            onChange={handleChange}
        >
            {BOARDS.map(option => (
                <option
                    key={option.value}
                    value={option.value}
                >
                    {option.label}
                </option>
            ))}
        </select>
    );
};

export default BoardSelect;
