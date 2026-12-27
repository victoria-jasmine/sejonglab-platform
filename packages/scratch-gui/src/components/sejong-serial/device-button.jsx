import React, {useCallback, useEffect, useState} from 'react';
import classNames from 'classnames';

import {getSerialBus} from './serial-bus.js';
import styles from './sejong-serial.css';

/**
 * Menu-bar button that connects/disconnects the SejongLab board.
 * Shares the serial bus singleton with the Arduino extension blocks.
 */
const DeviceButton = () => {
    const bus = getSerialBus();
    const [connected, setConnected] = useState(bus.isConnected());

    useEffect(() => bus.subscribe(() => setConnected(bus.isConnected())), [bus]);

    const handleClick = useCallback(() => {
        if (bus.isConnected()) {
            bus.disconnect();
        } else {
            bus.connect();
        }
    }, [bus]);

    return (
        <button
            className={classNames(styles.deviceButton, {[styles.deviceButtonConnected]: connected})}
            onClick={handleClick}
            title={connected ? '보드 연결 끊기' : '보드 연결하기'}
        >
            {connected ? '장치 연결됨' : '장치 추가'}
        </button>
    );
};

export default DeviceButton;
