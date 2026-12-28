/**
 * Shared Web Serial connection for SejongLab board blocks and the editor UI.
 *
 * The VM extensions and the GUI components are bundled separately, so the
 * single live connection is kept on globalThis. Whichever side loads first
 * creates it; the other side reuses the same object, port and line stream.
 * This file is duplicated in scratch-vm (extensions/sejonglab_arduino) and
 * scratch-gui (components/sejong-serial); keep both copies identical.
 *
 * Protocol: newline-terminated text at 115200 baud.
 * Board replies use `SENSOR:<key>:<value>` (numeric), `VALUE:<key>:<text>`
 * (string), `EVENT:<key>:<value>` (hat-block events) and `BT:<value>`
 * lines; every received line is also kept in `lines` for the serial panel.
 *
 * Mode: 'realtime' sends block commands to the board immediately.
 * 'upload' blocks realtime sends from blocks (send() without force) so a
 * program can be converted to a sketch and uploaded instead; explicit UI
 * sends (serial panel, text coding) pass {force: true}.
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
        stringValues: {},
        stringWaiters: {},
        events: {},
        btValue: '',
        btSeq: 0,
        lastLine: '',
        rxSeq: 0,
        mode: 'realtime',
        showText: false,
        showUpload: false,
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
        setMode (mode) {
            bus.mode = mode === 'upload' ? 'upload' : 'realtime';
            if (bus.mode === 'upload') bus.showUpload = true;
            bus.emit();
        },
        setShowText (show) {
            bus.showText = Boolean(show);
            bus.emit();
        },
        setShowUpload (show) {
            bus.showUpload = Boolean(show);
            bus.emit();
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
            bus.probeMicrobit();
            return true;
        },
        // A micro:bit running an upload-mode program hex no longer has
        // the realtime firmware on it (the program replaced it), so
        // blocks and event hats silently do nothing. Detect that case
        // by USB ID, ping for the firmware's READY reply, and explain
        // the fix in the serial panel instead of failing silently.
        probeMicrobit () {
            const port = bus.port;
            if (!port || typeof port.getInfo !== 'function') return;
            let info;
            try {
                info = port.getInfo();
            } catch {
                return;
            }
            // micro:bit DAPLink interface: VID 0x0D28, PID 0x0204.
            if (!info || info.usbVendorId !== 0x0D28 || info.usbProductId !== 0x0204) return;
            const reply = bus.waitForLine('READY', 3000);
            bus.send('MB_PING', {force: true});
            setTimeout(() => {
                if (bus.port === port) bus.send('MB_PING', {force: true});
            }, 1000);
            reply.then(line => {
                if (!line && bus.port === port) {
                    bus.handleLine('[안내] 마이크로비트에서 실시간 펌웨어 응답이 없어요. ' +
                        '업로드 모드 프로그램(sejonglab-program.hex)을 복사하면 실시간 펌웨어가 ' +
                        '그 프로그램으로 교체돼요. 실시간 모드를 쓰려면 "펌웨어 업로드"에서 ' +
                        'sejonglab-microbit.hex를 다시 내려받아 MICROBIT 드라이브에 복사한 뒤 ' +
                        '다시 연결해 주세요.');
                }
            });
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
        // Writes are serialized through a queue: getWriter() throws while
        // another write holds the lock, so concurrent block sends (a
        // touch hat firing during an OLED image transfer, reporter
        // polling, ...) used to fail intermittently.
        sendQueue: Promise.resolve(),
        enqueueWrite (bytes) {
            const write = async () => {
                if (!bus.port || !bus.port.writable) return false;
                const writer = bus.port.writable.getWriter();
                try {
                    await writer.write(bytes);
                } finally {
                    writer.releaseLock();
                }
                return true;
            };
            const result = bus.sendQueue.then(write, write);
            bus.sendQueue = result.catch(() => {});
            return result;
        },
        send (line, options) {
            if (bus.mode === 'upload' && !(options && options.force)) {
                return Promise.resolve(false);
            }
            if (!bus.port || !bus.port.writable) return Promise.resolve(false);
            return bus.enqueueWrite(new TextEncoder().encode(`${line}\n`));
        },
        sendRaw (text, options) {
            if (bus.mode === 'upload' && !(options && options.force)) {
                return Promise.resolve(false);
            }
            if (!bus.port || !bus.port.writable) return Promise.resolve(false);
            return bus.enqueueWrite(new TextEncoder().encode(text));
        },
        request (key, command, timeoutMs = 800) {
            if (!bus.port || bus.mode === 'upload') {
                return Promise.resolve(bus.sensorValues[key] || 0);
            }
            const reply = new Promise(resolve => {
                const waiters = bus.sensorWaiters[key] || (bus.sensorWaiters[key] = []);
                waiters.push(resolve);
                setTimeout(() => resolve(bus.sensorValues[key] || 0), timeoutMs);
            });
            bus.send(command);
            return reply;
        },
        requestText (key, command, timeoutMs = 1200) {
            if (!bus.port || bus.mode === 'upload') {
                return Promise.resolve(bus.stringValues[key] || '');
            }
            const reply = new Promise(resolve => {
                const waiters = bus.stringWaiters[key] || (bus.stringWaiters[key] = []);
                waiters.push(resolve);
                setTimeout(() => resolve(bus.stringValues[key] || ''), timeoutMs);
            });
            bus.send(command);
            return reply;
        },
        handleLine (line) {
            bus.lines.push(line);
            if (bus.lines.length > 200) bus.lines.splice(0, bus.lines.length - 200);
            bus.lastLine = line;
            bus.rxSeq++;
            const sensor = /^SENSOR:([^:]+):(-?\d+(?:\.\d+)?)$/.exec(line);
            const value = /^VALUE:([^:]+):(.*)$/.exec(line);
            const event = /^EVENT:([^:]+):(.*)$/.exec(line);
            if (sensor) {
                const key = sensor[1];
                const num = Number(sensor[2]);
                bus.sensorValues[key] = num;
                const waiters = bus.sensorWaiters[key] || [];
                delete bus.sensorWaiters[key];
                waiters.forEach(resolve => resolve(num));
            } else if (value) {
                const key = value[1];
                bus.stringValues[key] = value[2];
                const waiters = bus.stringWaiters[key] || [];
                delete bus.stringWaiters[key];
                waiters.forEach(resolve => resolve(value[2]));
            } else if (event) {
                const key = event[1];
                const prev = bus.events[key] || {value: '', seq: 0, valueSeqs: {}};
                // Count events per value as well as overall: a press and
                // release arriving between two hat polls would otherwise
                // collapse into the release and the press would be lost.
                const valueSeqs = Object.assign({}, prev.valueSeqs);
                valueSeqs[event[2]] = (valueSeqs[event[2]] || 0) + 1;
                bus.events[key] = {value: event[2], seq: prev.seq + 1, valueSeqs};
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
        // Wait for a reply line. Register the wait BEFORE sending the
        // command: searching `lines` afterwards misses replies once the
        // 200-line cap starts dropping old entries, and a fast reply can
        // also land before the search begins. Resolves with the matched
        // line, or null on timeout. `match` is an exact string, an array
        // of exact strings, or a predicate function.
        waitForLine (match, timeoutMs = 2000) {
            return new Promise(resolve => {
                let seenSeq = bus.rxSeq;
                let done = false;
                let timer = null;
                let unsubscribe = () => {};
                const finish = value => {
                    if (done) return;
                    done = true;
                    clearTimeout(timer);
                    unsubscribe();
                    resolve(value);
                };
                timer = setTimeout(() => finish(null), timeoutMs);
                unsubscribe = bus.subscribe(() => {
                    if (bus.rxSeq === seenSeq) return;
                    seenSeq = bus.rxSeq;
                    const line = bus.lastLine;
                    const hit = typeof match === 'function' ? match(line) :
                        (Array.isArray(match) ? match.includes(line) : line === match);
                    if (hit) finish(line);
                });
            });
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
