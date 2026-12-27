/**
 * Shared Web Serial connection for SejongLab board blocks and the editor UI.
 *
 * The VM extension and the GUI components are bundled separately, so the
 * single live connection is kept on globalThis. Whichever side loads first
 * creates it; the other side reuses the same object, port and line stream.
 *
 * Protocol: newline-terminated text at 115200 baud.
 * Board replies use `SENSOR:<key>:<value>` and `BT:<value>` lines; every
 * received line is also kept in `lines` for the serial monitor panel.
 */
const createBus = () => {
    const bus = {
        port: null,
        reader: null,
        buffer: '',
        lines: [],
        listeners: new Set(),
        sensorValues: {},
        sensorWaiters: {},
        btValue: '',
        btSeq: 0,
        emit () {
            bus.listeners.forEach(fn => {
                try {
                    fn(bus);
                } catch {
                    // A broken UI listener must not break the read loop.
                }
            });
        },
        subscribe (fn) {
            bus.listeners.add(fn);
            return () => bus.listeners.delete(fn);
        },
        isConnected () {
            return Boolean(bus.port);
        },
        async connect () {
            if (bus.port) return true;
            if (typeof navigator === 'undefined' || !navigator.serial) return false;
            let port;
            try {
                port = await navigator.serial.requestPort();
                await port.open({baudRate: 115200});
            } catch {
                bus.emit();
                return false;
            }
            // connect() is guarded by the bus.port check above, so no race.
            // eslint-disable-next-line require-atomic-updates
            bus.port = port;
            bus.readLoop();
            bus.emit();
            return true;
        },
        async disconnect () {
            if (!bus.port) return;
            const port = bus.port;
            bus.port = null;
            try {
                if (bus.reader) await bus.reader.cancel();
            } catch {
                // Reader already closed.
            }
            try {
                await port.close();
            } catch {
                // Port already closed.
            }
            bus.emit();
        },
        async send (line) {
            if (!bus.port || !bus.port.writable) return false;
            const writer = bus.port.writable.getWriter();
            try {
                await writer.write(new TextEncoder().encode(`${line}\n`));
            } finally {
                writer.releaseLock();
            }
            return true;
        },
        request (key, command, timeoutMs = 800) {
            if (!bus.port) return Promise.resolve(bus.sensorValues[key] || 0);
            const reply = new Promise(resolve => {
                const waiters = bus.sensorWaiters[key] || (bus.sensorWaiters[key] = []);
                waiters.push(resolve);
                setTimeout(() => resolve(bus.sensorValues[key] || 0), timeoutMs);
            });
            bus.send(command);
            return reply;
        },
        handleLine (line) {
            bus.lines.push(line);
            if (bus.lines.length > 200) bus.lines.splice(0, bus.lines.length - 200);
            const sensor = /^SENSOR:([^:]+):(-?\d+(?:\.\d+)?)$/.exec(line);
            if (sensor) {
                const key = sensor[1];
                const value = Number(sensor[2]);
                bus.sensorValues[key] = value;
                const waiters = bus.sensorWaiters[key] || [];
                delete bus.sensorWaiters[key];
                waiters.forEach(resolve => resolve(value));
            } else if (line.startsWith('BT:')) {
                bus.btValue = line.slice(3);
                bus.btSeq++;
            }
            bus.emit();
        },
        async readLoop () {
            const decoder = new TextDecoder();
            while (bus.port && bus.port.readable) {
                bus.reader = bus.port.readable.getReader();
                try {
                    for (;;) {
                        const {value, done} = await bus.reader.read();
                        if (done) break;
                        bus.buffer += decoder.decode(value, {stream: true});
                        let idx;
                        while ((idx = bus.buffer.indexOf('\n')) >= 0) {
                            const line = bus.buffer.slice(0, idx).trim();
                            bus.buffer = bus.buffer.slice(idx + 1);
                            if (line) bus.handleLine(line);
                        }
                    }
                } catch {
                    // Port closed or unplugged; fall through to cleanup.
                } finally {
                    try {
                        bus.reader.releaseLock();
                    } catch {
                        // Already released.
                    }
                    bus.reader = null;
                }
                break;
            }
            if (bus.port) {
                bus.port = null;
                bus.emit();
            }
        },
        clearLines () {
            bus.lines = [];
            bus.emit();
        }
    };
    return bus;
};

const getSerialBus = () => {
    if (!globalThis.__sejongLabSerialBus) {
        globalThis.__sejongLabSerialBus = createBus();
    }
    return globalThis.__sejongLabSerialBus;
};

module.exports = {getSerialBus};
