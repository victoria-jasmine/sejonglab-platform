const ArgumentType = require('../../extension-support/argument-type');
const BlockType = require('../../extension-support/block-type');
const Cast = require('../../util/cast');
const formatMessage = require('format-message');
const log = require('../../util/log');

/**
 * SejongLab ESP32 extension.
 *
 * Talks to an ESP32 (any model) or Arduino board over the Web Serial API
 * using a simple newline-terminated text protocol. The board must run
 * firmware that understands:
 *   DWRITE:<pin>:<0|1>      digital output
 *   SERVO:<pin>:<angle>     servo angle 0-180
 *   AREAD:<pin>             request analog value
 * and replies with:
 *   SENSOR:<pin>:<value>
 * Default baud rate is 115200.
 */
class SejongLabEsp32Blocks {
    constructor (runtime) {
        this.runtime = runtime;
        this._port = null;
        this._reader = null;
        this._readLoopPromise = null;
        this._buffer = '';
        this._sensorValues = {};
        this._sensorWaiters = {};
        runtime.on('RUNTIME_DISPOSED', () => {
            this.disconnect().catch(() => {});
        });
    }

    getInfo () {
        return {
            id: 'sejongEsp32',
            name: formatMessage({
                id: 'sejongEsp32.categoryName',
                default: '세종랩 ESP32',
                description: 'Label for the SejongLab ESP32 extension category'
            }),
            color1: '#0FBD8C',
            color2: '#0DA57A',
            color3: '#0B8E66',
            blocks: [
                {
                    opcode: 'connect',
                    blockType: BlockType.COMMAND,
                    text: formatMessage({
                        id: 'sejongEsp32.connect',
                        default: 'ESP32 연결하기',
                        description: 'Connect to an ESP32 board over Web Serial'
                    })
                },
                {
                    opcode: 'disconnect',
                    blockType: BlockType.COMMAND,
                    text: formatMessage({
                        id: 'sejongEsp32.disconnect',
                        default: 'ESP32 연결 끊기',
                        description: 'Disconnect from the ESP32 board'
                    })
                },
                {
                    opcode: 'isConnected',
                    blockType: BlockType.BOOLEAN,
                    text: formatMessage({
                        id: 'sejongEsp32.isConnected',
                        default: 'ESP32 연결됨?',
                        description: 'Whether the ESP32 board is connected'
                    })
                },
                '---',
                {
                    opcode: 'digitalWrite',
                    blockType: BlockType.COMMAND,
                    text: formatMessage({
                        id: 'sejongEsp32.digitalWrite',
                        default: '[PIN]번 핀 [STATE]',
                        description: 'Set a digital pin on or off'
                    }),
                    arguments: {
                        PIN: {type: ArgumentType.NUMBER, defaultValue: 2},
                        STATE: {type: ArgumentType.STRING, menu: 'pinState', defaultValue: '1'}
                    }
                },
                {
                    opcode: 'servoWrite',
                    blockType: BlockType.COMMAND,
                    text: formatMessage({
                        id: 'sejongEsp32.servoWrite',
                        default: '[PIN]번 핀 서보 [ANGLE]도로',
                        description: 'Move a servo to an angle'
                    }),
                    arguments: {
                        PIN: {type: ArgumentType.NUMBER, defaultValue: 13},
                        ANGLE: {type: ArgumentType.NUMBER, defaultValue: 90}
                    }
                },
                {
                    opcode: 'analogRead',
                    blockType: BlockType.REPORTER,
                    text: formatMessage({
                        id: 'sejongEsp32.analogRead',
                        default: '[PIN]번 핀 센서값',
                        description: 'Read an analog sensor value from a pin'
                    }),
                    arguments: {
                        PIN: {type: ArgumentType.NUMBER, defaultValue: 34}
                    }
                }
            ],
            menus: {
                pinState: {
                    acceptReporters: true,
                    items: [
                        {text: '켜기', value: '1'},
                        {text: '끄기', value: '0'}
                    ]
                }
            }
        };
    }

    async connect () {
        if (this._port) return;
        if (typeof navigator === 'undefined' || !navigator.serial) {
            log.warn('SejongLab ESP32: Web Serial is not supported in this browser.');
            return;
        }
        try {
            this._port = await navigator.serial.requestPort();
            await this._port.open({baudRate: 115200});
            this._readLoopPromise = this._readLoop();
        } catch (e) {
            log.warn(`SejongLab ESP32: connection failed: ${e.message}`);
            this._port = null;
        }
    }

    async disconnect () {
        if (!this._port) return;
        const port = this._port;
        this._port = null;
        try {
            if (this._reader) await this._reader.cancel();
        } catch { /* reader already closed */ }
        try {
            await port.close();
        } catch { /* port already closed */ }
    }

    isConnected () {
        return Boolean(this._port);
    }

    async _readLoop () {
        const decoder = new TextDecoder();
        while (this._port && this._port.readable) {
            this._reader = this._port.readable.getReader();
            try {
                for (;;) {
                    const {value, done} = await this._reader.read();
                    if (done) break;
                    this._buffer += decoder.decode(value, {stream: true});
                    let idx;
                    while ((idx = this._buffer.indexOf('\n')) >= 0) {
                        const line = this._buffer.slice(0, idx).trim();
                        this._buffer = this._buffer.slice(idx + 1);
                        this._handleLine(line);
                    }
                }
            } catch (e) {
                log.warn(`SejongLab ESP32: read error: ${e.message}`);
            } finally {
                try {
                    this._reader.releaseLock();
                } catch { /* already released */ }
                this._reader = null;
            }
            break;
        }
    }

    _handleLine (line) {
        const match = /^SENSOR:(\d+):(-?\d+(?:\.\d+)?)$/.exec(line);
        if (!match) return;
        const pin = match[1];
        const value = Number(match[2]);
        this._sensorValues[pin] = value;
        const waiters = this._sensorWaiters[pin] || [];
        delete this._sensorWaiters[pin];
        waiters.forEach(resolve => resolve(value));
    }

    async _send (line) {
        if (!this._port || !this._port.writable) return;
        const writer = this._port.writable.getWriter();
        try {
            await writer.write(new TextEncoder().encode(`${line}\n`));
        } finally {
            writer.releaseLock();
        }
    }

    digitalWrite (args) {
        const pin = Math.round(Cast.toNumber(args.PIN));
        const state = Cast.toString(args.STATE) === '0' ? 0 : 1;
        return this._send(`DWRITE:${pin}:${state}`);
    }

    servoWrite (args) {
        const pin = Math.round(Cast.toNumber(args.PIN));
        const angle = Math.max(0, Math.min(180, Math.round(Cast.toNumber(args.ANGLE))));
        return this._send(`SERVO:${pin}:${angle}`);
    }

    async analogRead (args) {
        const pin = Math.round(Cast.toNumber(args.PIN));
        if (!this._port) return this._sensorValues[pin] || 0;
        const reply = new Promise(resolve => {
            const waiters = this._sensorWaiters[pin] || (this._sensorWaiters[pin] = []);
            waiters.push(resolve);
            setTimeout(() => resolve(this._sensorValues[pin] || 0), 500);
        });
        await this._send(`AREAD:${pin}`);
        return reply;
    }
}

module.exports = SejongLabEsp32Blocks;
