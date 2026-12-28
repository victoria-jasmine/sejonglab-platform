const ArgumentType = require('../../extension-support/argument-type');
const BlockType = require('../../extension-support/block-type');
const Cast = require('../../util/cast');
const formatMessage = require('format-message');
const {getSerialBus} = require('../sejonglab_arduino/serial-bus');

/**
 * SejongLab ESP32 (classic ESP32-WROOM) extension.
 *
 * Block set follows the classroom MicroPython examples for the basic
 * ESP32 board: NeoPixel (GPIO14, 12 LEDs), CDS light sensor (ADC GPIO4),
 * DHT11 (GPIO27), SSD1306 OLED 128x64 (I2C SDA=22, SCL=21), touch inputs
 * (GPIO33/32/35/34), TCS34725 color sensor (I2C SCL=16, SDA=17) and BLE
 * peripheral. Commands are newline-terminated text at 115200 baud with an
 * E32_ prefix; numeric replies use SENSOR:<key>:<value>, string replies
 * VALUE:<key>:<text>, hat events EVENT:<key>:<value>. The firmware lives
 * in firmware/sejonglab_esp32 in this repo and the connection is shared
 * with the editor UI through the serial bus.
 */
const clamp = (value, min, max) => Math.max(min, Math.min(max, Math.round(Cast.toNumber(value))));
const clean = value => Cast.toString(value).replace(/[\r\n:]/g, ' ');
const color = value => Cast.toString(value).replace(/[^#0-9a-fA-F]/g, '') || '#ffffff';

const cmd = (opcode, text, args) => ({
    opcode,
    blockType: BlockType.COMMAND,
    text,
    arguments: args || {}
});
const rep = (opcode, text, args) => ({
    opcode,
    blockType: BlockType.REPORTER,
    text,
    arguments: args || {}
});
const bool = (opcode, text, args) => ({
    opcode,
    blockType: BlockType.BOOLEAN,
    text,
    arguments: args || {}
});
const hat = (opcode, text, args) => ({
    opcode,
    blockType: BlockType.HAT,
    text,
    isEdgeActivated: true,
    restartExistingThreads: true,
    arguments: args || {}
});
const pinArg = defaultValue => ({type: ArgumentType.STRING, menu: 'pins', defaultValue: String(defaultValue)});
const numArg = defaultValue => ({type: ArgumentType.NUMBER, defaultValue});
const strArg = defaultValue => ({type: ArgumentType.STRING, defaultValue});
const menuArg = (menu, defaultValue) => ({type: ArgumentType.STRING, menu, defaultValue});
const colorArg = defaultValue => ({type: ArgumentType.COLOR, defaultValue});

/**
 * Pack RGBA pixels into the 1-bit row-major bitmap Adafruit drawBitmap
 * expects (MSB first). Dark pixels become lit OLED pixels.
 * @param {Uint8ClampedArray} pixels RGBA pixel data.
 * @param {number} width Image width in pixels.
 * @param {number} height Image height in pixels.
 * @returns {Uint8Array} Packed bitmap bytes.
 */
const packBitmap = (pixels, width, height) => {
    const rowBytes = Math.ceil(width / 8);
    const bytes = new Uint8Array(rowBytes * height);
    for (let y = 0; y < height; y++) {
        for (let x = 0; x < width; x++) {
            const i = ((y * width) + x) * 4;
            const luminance = ((pixels[i] * 299) + (pixels[i + 1] * 587) +
                (pixels[i + 2] * 114)) / 1000;
            if (luminance < 128) {
                bytes[(y * rowBytes) + Math.floor(x / 8)] |=
                    0x80 >> (x % 8);
            }
        }
    }
    return bytes;
};

const bytesToBase64 = bytes => {
    let binary = '';
    bytes.forEach(byte => {
        binary += String.fromCharCode(byte);
    });
    return btoa(binary);
};

class SejongLabEsp32Blocks {
    constructor (runtime) {
        this.runtime = runtime;
        this.bus = getSerialBus();
        this._lastEventSeq = {};
        this._started = false;
        runtime.on('RUNTIME_DISPOSED', () => {
            this.bus.disconnect().catch(() => {});
        });
        // Start-block convention (all boards): realtime mode runs device
        // blocks under the standard green-flag hat; the board "start"
        // hat below is the upload/download-mode entry point. It also
        // fires on green flag so existing realtime projects keep working.
        runtime.on('PROJECT_START', () => {
            this._started = true;
        });
        runtime.on('PROJECT_STOP_ALL', () => {
            this._started = false;
        });
    }

    getInfo () {
        return {
            id: 'sejongEsp32Basic',
            name: formatMessage({
                id: 'sejongEsp32Basic.categoryName',
                default: '세종랩 ESP32',
                description: 'Label for the SejongLab ESP32 extension category'
            }),
            color1: '#0FBD8C',
            color2: '#0B9E74',
            color3: '#087F5B',
            subcategoryPrefix: 'ESP32',
            subcategories: ['연결', '핀', '네오픽셀', '조도 센서', '온습도 센서', 'OLED', '터치 센서', '컬러 센서', '블루투스'],
            blocks: [
                cmd('connect', 'ESP32 연결하기'),
                cmd('disconnect', 'ESP32 연결 끊기'),
                bool('isConnected', 'ESP32 연결됨?'),
                hat('whenStart', 'ESP32 시작 시 (업로드 모드)'),
                '---',
                cmd('pinMode', '[PIN]번 핀 모드를 [MODE]로 설정', {
                    PIN: {type: ArgumentType.STRING, menu: 'gpioPins', defaultValue: '2'},
                    MODE: menuArg('pinModes', 'OUTPUT')
                }),
                rep('digitalRead', '[PIN]번 핀 디지털 읽기', {
                    PIN: {type: ArgumentType.STRING, menu: 'gpioPins', defaultValue: '34'}
                }),
                cmd('digitalWrite', '[PIN]번 핀 디지털 출력 [LEVEL]', {
                    PIN: {type: ArgumentType.STRING, menu: 'gpioPins', defaultValue: '2'},
                    LEVEL: menuArg('pinLevels', '1')
                }),
                rep('analogRead', '[PIN]번 핀 아날로그 읽기 (0~4095)', {
                    PIN: {type: ArgumentType.STRING, menu: 'gpioPins', defaultValue: '34'}
                }),
                cmd('pwmWrite', '[PIN]번 핀 PWM 출력 [VALUE] (0~255)', {
                    PIN: {type: ArgumentType.STRING, menu: 'gpioPins', defaultValue: '2'},
                    VALUE: numArg(128)
                }),
                '---',
                cmd('neoInit', '네오픽셀 [PIN]번 핀 LED [COUNT]개 사용하기', {
                    PIN: pinArg(14),
                    COUNT: numArg(12)
                }),
                cmd('neoSet', '네오픽셀 [INDEX]번째 LED 색상 [COLOR] 켜기', {
                    INDEX: numArg(0),
                    COLOR: colorArg('#ffffff')
                }),
                cmd('neoSetRgb', '네오픽셀 [INDEX]번째 LED 빨강 [R] 초록 [G] 파랑 [B]', {
                    INDEX: numArg(0),
                    R: numArg(255),
                    G: numArg(255),
                    B: numArg(255)
                }),
                cmd('neoAll', '네오픽셀 전체 색상 [COLOR] 켜기', {
                    COLOR: colorArg('#ffffff')
                }),
                cmd('neoOff', '네오픽셀 전체 끄기'),
                cmd('neoBrightness', '네오픽셀 밝기 [LEVEL] 설정 (0~255)', {
                    LEVEL: numArg(255)
                }),
                '---',
                rep('cdsRead', '조도 센서(CDS) [PIN]번 핀 값', {PIN: pinArg(4)}),
                '---',
                rep('dhtTemp', '온습도 센서(DHT11) [PIN]번 핀 온도', {PIN: pinArg(27)}),
                rep('dhtHumi', '온습도 센서(DHT11) [PIN]번 핀 습도', {PIN: pinArg(27)}),
                '---',
                cmd('oledInit', 'OLED 화면 SDA [SDA]번 SCL [SCL]번 핀 사용하기', {
                    SDA: pinArg(22),
                    SCL: pinArg(21)
                }),
                cmd('oledText', 'OLED 화면 X [X] Y [Y] 위치에 [TEXT] 표시', {
                    X: numArg(10),
                    Y: numArg(20),
                    TEXT: strArg('SEJONGLAB')
                }),
                cmd('oledClear', 'OLED 화면 지우기'),
                cmd('oledImage', 'OLED 화면에 이미지 파일 표시하기'),
                '---',
                hat('whenTouch', '터치 센서 [PIN] 눌렸을 때', {
                    PIN: {type: ArgumentType.STRING, menu: 'touchPins', defaultValue: '33'}
                }),
                bool('touchPressed', '터치 센서 [PIN] 눌림?', {
                    PIN: {type: ArgumentType.STRING, menu: 'touchPins', defaultValue: '33'}
                }),
                '---',
                cmd('colorInit', '컬러 센서 SCL [SCL]번 SDA [SDA]번 핀 사용하기', {
                    SCL: pinArg(16),
                    SDA: pinArg(17)
                }),
                rep('colorRed', '컬러 센서 빨강 값'),
                rep('colorGreen', '컬러 센서 초록 값'),
                rep('colorBlue', '컬러 센서 파랑 값'),
                rep('colorDominant', '컬러 센서 가장 강한 색'),
                bool('colorIs', '컬러 센서 색이 [COLOR]인가?', {
                    COLOR: menuArg('dominantColors', '빨강')
                }),
                '---',
                cmd('bleInit', '블루투스 이름 [NAME]으로 시작하기', {
                    NAME: strArg('SEJONGLAB')
                }),
                hat('whenBle', '블루투스 신호를 받으면'),
                rep('bleValue', '블루투스로 받은 값'),
                cmd('bleSend', '블루투스로 [TEXT] 보내기', {TEXT: strArg('hello')})
            ],
            menus: {
                gpioPins: {
                    acceptReporters: false,
                    // GPIO34/35/36/39 are input-only (no output, PWM or
                    // internal pull-up/pull-down) on the classic ESP32.
                    items: [2, 4, 5, 12, 13, 14, 15, 16, 17, 18, 19, 21, 22,
                        23, 25, 26, 27, 32, 33, 34, 35, 36, 39]
                        .map(pin => ({
                            text: pin >= 34 ? `${pin} (입력 전용)` : String(pin),
                            value: String(pin)
                        }))
                },
                pinModes: {
                    acceptReporters: false,
                    items: [
                        {text: '입력', value: 'INPUT'},
                        {text: '출력', value: 'OUTPUT'},
                        {text: '풀업 입력', value: 'INPUT_PULLUP'},
                        {text: '풀다운 입력', value: 'INPUT_PULLDOWN'}
                    ]
                },
                pinLevels: {
                    acceptReporters: false,
                    items: [
                        {text: '켜기 (HIGH)', value: '1'},
                        {text: '끄기 (LOW)', value: '0'}
                    ]
                },
                pins: {
                    acceptReporters: false,
                    items: [4, 5, 12, 13, 14, 15, 16, 17, 18, 19, 21, 22, 23,
                        25, 26, 27, 32, 33, 34, 35, 36, 39]
                        .map(pin => ({text: String(pin), value: String(pin)}))
                },
                touchPins: {
                    acceptReporters: false,
                    items: [
                        {text: '1번 (OUT1, GPIO33)', value: '33'},
                        {text: '2번 (OUT2, GPIO32)', value: '32'},
                        {text: '3번 (OUT3, GPIO35)', value: '35'},
                        {text: '4번 (OUT4, GPIO34)', value: '34'}
                    ]
                },
                dominantColors: {
                    acceptReporters: false,
                    items: ['빨강', '초록', '파랑'].map(name => ({text: name, value: name}))
                }
            }
        };
    }

    connect () {
        return this.bus.connect();
    }

    disconnect () {
        return this.bus.disconnect();
    }

    isConnected () {
        return this.bus.isConnected();
    }

    whenStart () {
        return this._started;
    }

    pinMode (args) {
        return this.bus.send(
            `E32_PIN_MODE:${Cast.toString(args.PIN)}:${Cast.toString(args.MODE)}`);
    }

    digitalRead (args) {
        const pin = Cast.toString(args.PIN);
        return this.bus.request(`E32_DREAD_${pin}`, `E32_DREAD:${pin}`, 1000);
    }

    digitalWrite (args) {
        return this.bus.send(
            `E32_DWRITE:${Cast.toString(args.PIN)}:${Cast.toString(args.LEVEL) === '0' ? 0 : 1}`);
    }

    analogRead (args) {
        const pin = Cast.toString(args.PIN);
        return this.bus.request(`E32_AREAD_${pin}`, `E32_AREAD:${pin}`, 1000);
    }

    pwmWrite (args) {
        return this.bus.send(
            `E32_PWM:${Cast.toString(args.PIN)}:${clamp(args.VALUE, 0, 255)}`);
    }

    neoInit (args) {
        return this.bus.send(
            `E32_NEO_INIT:${Cast.toString(args.PIN)}:${clamp(args.COUNT, 1, 300)}`);
    }

    neoSet (args) {
        return this.bus.send(
            `E32_NEO_SET:${clamp(args.INDEX, 0, 299)}:${color(args.COLOR)}`);
    }

    neoSetRgb (args) {
        return this.bus.send(
            `E32_NEO_SET_RGB:${clamp(args.INDEX, 0, 299)}:${clamp(args.R, 0, 255)}:` +
            `${clamp(args.G, 0, 255)}:${clamp(args.B, 0, 255)}`);
    }

    neoAll (args) {
        return this.bus.send(`E32_NEO_ALL:${color(args.COLOR)}`);
    }

    neoOff () {
        return this.bus.send('E32_NEO_OFF');
    }

    neoBrightness (args) {
        return this.bus.send(`E32_NEO_BRIGHT:${clamp(args.LEVEL, 0, 255)}`);
    }

    cdsRead (args) {
        const pin = Cast.toString(args.PIN);
        return this.bus.request(`E32_CDS_${pin}`, `E32_CDS:${pin}`, 1000);
    }

    dhtTemp (args) {
        const pin = Cast.toString(args.PIN);
        return this.bus.request(`E32_DHT_TEMP_${pin}`, `E32_DHT_TEMP:${pin}`, 2000);
    }

    dhtHumi (args) {
        const pin = Cast.toString(args.PIN);
        return this.bus.request(`E32_DHT_HUMI_${pin}`, `E32_DHT_HUMI:${pin}`, 2000);
    }

    oledInit (args) {
        return this.bus.send(
            `E32_OLED_INIT:${Cast.toString(args.SDA)}:${Cast.toString(args.SCL)}`);
    }

    oledText (args) {
        return this.bus.send(
            `E32_OLED_TEXT:${clamp(args.X, 0, 127)}:${clamp(args.Y, 0, 63)}:${clean(args.TEXT)}`);
    }

    oledClear () {
        return this.bus.send('E32_OLED_CLEAR');
    }

    async oledImageSend (bytes) {
        if (!this.bus.isConnected()) return false;
        if (this._oledSending) {
            this.bus.handleLine('[OLED 이미지] 이미 전송 중이에요. 잠시 기다려 주세요');
            return false;
        }
        this._oledSending = true;
        try {
            return await this._oledImageTransfer(bytes);
        } finally {
            this._oledSending = false;
        }
    }

    // Send one command and wait for its reply, retrying on timeout.
    // Chunk writes are idempotent (same offset overwrites), BEGIN
    // resets the buffer and END redisplays, so every step is safe to
    // resend when an ACK is lost to a busy board or a full RX buffer.
    async _oledCommand (command, okLines, unsupportedLines) {
        for (let attempt = 0; attempt < 3; attempt++) {
            // Register the reply wait before sending, so a fast ACK
            // cannot slip past unnoticed.
            const reply = this.bus.waitForLine(
                [...okLines, ...unsupportedLines], 3000);
            await this.bus.send(command);
            const line = await reply;
            if (line) return line;
        }
        return null;
    }

    async _oledImageTransfer (bytes) {
        const begin = await this._oledCommand(
            `E32_OLED_IMG_BEGIN:128:64:${bytes.length}`,
            ['OK:E32_OLED_IMG_BEGIN'], ['UNSUPPORTED:E32_OLED_IMG_BEGIN']);
        if (!begin) {
            this.bus.handleLine('[OLED 이미지] 전송 실패: 보드 응답이 없어요');
            return false;
        }
        if (begin.startsWith('UNSUPPORTED')) {
            this.bus.handleLine(
                '[OLED 이미지] OLED를 찾지 못했어요. 배선(SDA 22, SCL 21)과 전원, ' +
                '기본 ESP32 펌웨어를 최신으로 올렸는지 확인해 주세요');
            return false;
        }
        const chunkSize = 48;
        for (let offset = 0; offset < bytes.length; offset += chunkSize) {
            const chunk = bytes.subarray(offset, offset + chunkSize);
            const ack = await this._oledCommand(
                `E32_OLED_IMG_DATA:${offset}:${bytesToBase64(chunk)}`,
                [`OK:E32_OLED_IMG_DATA:${offset}`],
                ['UNSUPPORTED:E32_OLED_IMG_DATA']);
            if (!ack || ack.startsWith('UNSUPPORTED')) {
                this.bus.handleLine('[OLED 이미지] 전송 실패: 보드 응답이 없어요');
                return false;
            }
            const percent = Math.round(
                Math.min(offset + chunkSize, bytes.length) / bytes.length * 100);
            this.bus.handleLine(`[OLED 이미지] 전송 중 ${percent}%`);
        }
        const done = await this._oledCommand(
            'E32_OLED_IMG_END',
            ['OK:E32_OLED_IMG'], ['UNSUPPORTED:E32_OLED_IMG']);
        const shown = Boolean(done && done.startsWith('OK'));
        this.bus.handleLine(shown ?
            '[OLED 이미지] 표시 완료' : '[OLED 이미지] 표시 실패');
        return shown;
    }

    oledImage () {
        if (typeof document === 'undefined') return Promise.resolve(false);
        return new Promise(resolve => {
            const input = document.createElement('input');
            input.type = 'file';
            input.accept = 'image/*';
            input.onchange = async () => {
                const file = input.files && input.files[0];
                if (!file) {
                    resolve(false);
                    return;
                }
                try {
                    const bitmap = await createImageBitmap(file);
                    const canvas = document.createElement('canvas');
                    canvas.width = 128;
                    canvas.height = 64;
                    const ctx = canvas.getContext('2d');
                    ctx.fillStyle = '#ffffff';
                    ctx.fillRect(0, 0, 128, 64);
                    const scale = Math.min(128 / bitmap.width, 64 / bitmap.height);
                    const width = Math.round(bitmap.width * scale);
                    const height = Math.round(bitmap.height * scale);
                    ctx.drawImage(bitmap, Math.round((128 - width) / 2),
                        Math.round((64 - height) / 2), width, height);
                    const pixels = ctx.getImageData(0, 0, 128, 64).data;
                    resolve(await this.oledImageSend(packBitmap(pixels, 128, 64)));
                } catch {
                    this.bus.handleLine('[OLED 이미지] 파일을 읽지 못했어요');
                    resolve(false);
                }
            };
            input.click();
        });
    }

    whenTouch (args, util) {
        const pin = Cast.toString(args.PIN);
        const event = this.bus.events[`E32_TOUCH_${pin}`];
        if (!event) return false;
        // Consume each event per hat block, not per pin, so several hats
        // watching the same pin each get their transition.
        const hatKey = util && util.thread && util.thread.topBlock ?
            `${util.target.id}:${util.thread.topBlock}` : `touch:${pin}`;
        // Count presses, not just the latest value: a short tap sends
        // press then release between two polls, and looking only at the
        // latest value would miss the press entirely.
        const pressSeq = event.valueSeqs ? (event.valueSeqs['1'] || 0) : event.seq;
        if (this._lastEventSeq[hatKey] === pressSeq) return false;
        this._lastEventSeq[hatKey] = pressSeq;
        return pressSeq > 0;
    }

    async touchPressed (args) {
        const pin = Cast.toString(args.PIN);
        const value = await this.bus.request(`E32_TOUCH_${pin}`, `E32_TOUCH:${pin}`, 1000);
        return value > 0;
    }

    colorInit (args) {
        return this.bus.send(
            `E32_COLOR_INIT:${Cast.toString(args.SCL)}:${Cast.toString(args.SDA)}`);
    }

    colorRed () {
        return this.bus.request('E32_COLOR_R', 'E32_COLOR:R', 2000);
    }

    colorGreen () {
        return this.bus.request('E32_COLOR_G', 'E32_COLOR:G', 2000);
    }

    colorBlue () {
        return this.bus.request('E32_COLOR_B', 'E32_COLOR:B', 2000);
    }

    colorDominant () {
        return this.bus.requestText('E32_COLOR_DOM', 'E32_COLOR_DOM', 2000);
    }

    async colorIs (args) {
        const dominant = await this.colorDominant();
        return dominant === Cast.toString(args.COLOR);
    }

    bleInit (args) {
        return this.bus.send(`E32_BLE_INIT:${clean(args.NAME) || 'SEJONGLAB'}`);
    }

    whenBle (args, util) {
        const event = this.bus.events.E32_BLE;
        if (!event) return false;
        const hatKey = util && util.thread && util.thread.topBlock ?
            `${util.target.id}:${util.thread.topBlock}` : 'ble';
        if (this._lastEventSeq[hatKey] === event.seq) return false;
        this._lastEventSeq[hatKey] = event.seq;
        return true;
    }

    bleValue () {
        return this.bus.btValue;
    }

    bleSend (args) {
        return this.bus.send(`E32_BLE_SEND:${clean(args.TEXT)}`);
    }
}

SejongLabEsp32Blocks.packBitmap = packBitmap;
module.exports = SejongLabEsp32Blocks;
