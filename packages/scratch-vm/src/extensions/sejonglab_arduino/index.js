const ArgumentType = require('../../extension-support/argument-type');
const BlockType = require('../../extension-support/block-type');
const Cast = require('../../util/cast');
const formatMessage = require('format-message');
const {getSerialBus} = require('./serial-bus');

/**
 * SejongLab Arduino extension.
 *
 * Talks to an Arduino Uno (or compatible) board over the Web Serial API
 * using a newline-terminated text protocol at 115200 baud. The board must
 * run the SejongLab firmware (firmware/sejonglab_arduino in this repo).
 * The connection is shared with the editor's device button and serial
 * panel through the serial bus singleton.
 */
const digitalPinItems = () => {
    const items = [];
    for (let pin = 2; pin <= 13; pin++) {
        items.push({text: `D${pin}`, value: String(pin)});
    }
    return items;
};

const analogPinItems = () => {
    const items = [];
    for (let pin = 0; pin <= 5; pin++) {
        items.push({text: `A${pin}`, value: String(pin)});
    }
    return items;
};

const clamp = (value, min, max) => Math.max(min, Math.min(max, Math.round(Cast.toNumber(value))));

class SejongLabArduinoBlocks {
    constructor (runtime) {
        this.runtime = runtime;
        this.bus = getSerialBus();
        this._lastBtSeq = {};
        this._started = false;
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
        runtime.on('RUNTIME_DISPOSED', () => {
            this.bus.disconnect().catch(() => {});
        });
    }

    getInfo () {
        return {
            id: 'sejongArduino',
            name: formatMessage({
                id: 'sejongArduino.categoryName',
                default: '세종랩 아두이노',
                description: 'Label for the SejongLab Arduino extension category'
            }),
            color1: '#8E44AD',
            color2: '#7D3C98',
            color3: '#6C3483',
            subcategoryPrefix: '아두이노',
            subcategories: ['연결', '기본', 'LCD', '센서', '블루투스', '출력', '네오픽셀', 'MP3', '모터·서보', '도트매트릭스'],
            blocks: [
                {
                    opcode: 'whenStart',
                    blockType: BlockType.HAT,
                    text: '아두이노 시작 시 (업로드 모드)',
                    isEdgeActivated: true,
                    restartExistingThreads: true
                },
                {
                    opcode: 'connect',
                    blockType: BlockType.COMMAND,
                    text: '아두이노 연결하기'
                },
                {
                    opcode: 'disconnect',
                    blockType: BlockType.COMMAND,
                    text: '아두이노 연결 끊기'
                },
                {
                    opcode: 'isConnected',
                    blockType: BlockType.BOOLEAN,
                    text: '아두이노 연결됨?'
                },
                '---',
                {
                    opcode: 'digitalWrite',
                    blockType: BlockType.COMMAND,
                    text: '[PIN]번 핀 [STATE]',
                    arguments: {
                        PIN: {type: ArgumentType.NUMBER, defaultValue: 6},
                        STATE: {type: ArgumentType.STRING, menu: 'pinState', defaultValue: '1'}
                    }
                },
                {
                    opcode: 'servoWrite',
                    blockType: BlockType.COMMAND,
                    text: '[PIN]번 핀 서보 [ANGLE]도로',
                    arguments: {
                        PIN: {type: ArgumentType.NUMBER, defaultValue: 8},
                        ANGLE: {type: ArgumentType.NUMBER, defaultValue: 90}
                    }
                },
                {
                    opcode: 'analogRead',
                    blockType: BlockType.REPORTER,
                    text: '[PIN]번 핀 센서값',
                    arguments: {
                        PIN: {type: ArgumentType.NUMBER, defaultValue: 0}
                    }
                },
                '---',
                {
                    opcode: 'lcdInit',
                    blockType: BlockType.COMMAND,
                    text: '1602 I2C LCD 초기화 [ADDR]',
                    arguments: {
                        ADDR: {type: ArgumentType.STRING, menu: 'lcdAddr', defaultValue: '0x27'}
                    }
                },
                {
                    opcode: 'lcdCursor',
                    blockType: BlockType.COMMAND,
                    text: 'LCD 커서 행: [ROW] 열: [COL] 로 이동',
                    arguments: {
                        ROW: {type: ArgumentType.STRING, menu: 'lcdRow', defaultValue: '0'},
                        COL: {type: ArgumentType.STRING, menu: 'lcdCol', defaultValue: '0'}
                    }
                },
                {
                    opcode: 'lcdText',
                    blockType: BlockType.COMMAND,
                    text: 'LCD 에 문자 [TEXT] 출력',
                    arguments: {
                        TEXT: {type: ArgumentType.STRING, defaultValue: 'sejonglab'}
                    }
                },
                {
                    opcode: 'lcdNumber',
                    blockType: BlockType.COMMAND,
                    text: 'LCD 에 숫자 [NUM] 출력',
                    arguments: {
                        NUM: {type: ArgumentType.NUMBER, defaultValue: 0}
                    }
                },
                {
                    opcode: 'lcdClear',
                    blockType: BlockType.COMMAND,
                    text: 'LCD 지우기'
                },
                '---',
                {
                    opcode: 'dhtTemp',
                    blockType: BlockType.REPORTER,
                    text: '온습도센서 설정 [PIN] 핀의 온도',
                    arguments: {
                        PIN: {type: ArgumentType.STRING, menu: 'digitalPins', defaultValue: '4'}
                    }
                },
                {
                    opcode: 'dhtHumi',
                    blockType: BlockType.REPORTER,
                    text: '온습도센서 설정 [PIN] 핀의 습도',
                    arguments: {
                        PIN: {type: ArgumentType.STRING, menu: 'digitalPins', defaultValue: '4'}
                    }
                },
                {
                    opcode: 'ultraSetup',
                    blockType: BlockType.COMMAND,
                    text: '초음파센서(HC-SR04) Trig [TRIG] 핀 Echo [ECHO] 핀 설정',
                    arguments: {
                        TRIG: {type: ArgumentType.STRING, menu: 'digitalPins', defaultValue: '13'},
                        ECHO: {type: ArgumentType.STRING, menu: 'digitalPins', defaultValue: '12'}
                    }
                },
                {
                    opcode: 'ultraDistance',
                    blockType: BlockType.REPORTER,
                    text: '초음파센서 감지거리 (cm)'
                },
                '---',
                {
                    opcode: 'btSetup',
                    blockType: BlockType.COMMAND,
                    text: 'HC-06 블루투스 모듈 Rx: [RX] Tx: [TX] 통신속도 [BAUD]',
                    arguments: {
                        RX: {type: ArgumentType.STRING, menu: 'digitalPins', defaultValue: '2'},
                        TX: {type: ArgumentType.STRING, menu: 'digitalPins', defaultValue: '3'},
                        BAUD: {type: ArgumentType.STRING, menu: 'btBaud', defaultValue: '9600'}
                    }
                },
                {
                    opcode: 'btName',
                    blockType: BlockType.COMMAND,
                    text: '블루투스 이름을 [NAME] 로 변경하기',
                    arguments: {
                        NAME: {type: ArgumentType.STRING, defaultValue: 'SEJONGLAB'}
                    }
                },
                {
                    opcode: 'whenBtReceived',
                    blockType: BlockType.HAT,
                    text: '블루투스 신호를 받으면'
                },
                {
                    opcode: 'btRead',
                    blockType: BlockType.REPORTER,
                    text: '블루투스값 읽기'
                },
                {
                    opcode: 'btSend',
                    blockType: BlockType.COMMAND,
                    text: '블루투스로 센서값 [VALUE] 보내기',
                    arguments: {
                        VALUE: {type: ArgumentType.NUMBER, defaultValue: 0}
                    }
                },
                '---',
                {
                    opcode: 'buzzer',
                    blockType: BlockType.COMMAND,
                    text: '수동부저 [PIN] 번 핀, 음계 [NOTE], [BEATS] 박자로 연주',
                    arguments: {
                        PIN: {type: ArgumentType.STRING, menu: 'digitalPins', defaultValue: '5'},
                        NOTE: {type: ArgumentType.STRING, menu: 'notes', defaultValue: '370'},
                        BEATS: {type: ArgumentType.NUMBER, defaultValue: 1}
                    }
                },
                {
                    opcode: 'rgbLed',
                    blockType: BlockType.COMMAND,
                    text: 'RGB LED R핀 [RPIN] G핀 [GPIN] B핀 [BPIN] : 빨강 [R], 초록 [G], 파랑 [B]',
                    arguments: {
                        RPIN: {type: ArgumentType.STRING, menu: 'digitalPins', defaultValue: '9'},
                        GPIN: {type: ArgumentType.STRING, menu: 'digitalPins', defaultValue: '10'},
                        BPIN: {type: ArgumentType.STRING, menu: 'digitalPins', defaultValue: '11'},
                        R: {type: ArgumentType.NUMBER, defaultValue: 100},
                        G: {type: ArgumentType.NUMBER, defaultValue: 100},
                        B: {type: ArgumentType.NUMBER, defaultValue: 100}
                    }
                },
                {
                    opcode: 'led6On',
                    blockType: BlockType.COMMAND,
                    text: 'LED([PIN]) 켜기',
                    arguments: {
                        PIN: {type: ArgumentType.STRING, menu: 'digitalPins', defaultValue: '6'}
                    }
                },
                {
                    opcode: 'led6Off',
                    blockType: BlockType.COMMAND,
                    text: 'LED([PIN]) 끄기',
                    arguments: {
                        PIN: {type: ArgumentType.STRING, menu: 'digitalPins', defaultValue: '6'}
                    }
                },
                {
                    opcode: 'soilRead',
                    blockType: BlockType.REPORTER,
                    text: '토양수분센서([PIN]) 값 읽기',
                    arguments: {
                        PIN: {type: ArgumentType.STRING, menu: 'analogPins', defaultValue: '1'}
                    }
                },
                {
                    opcode: 'lightRead',
                    blockType: BlockType.REPORTER,
                    text: '조도센서([PIN]) 값 읽기',
                    arguments: {
                        PIN: {type: ArgumentType.STRING, menu: 'analogPins', defaultValue: '0'}
                    }
                },
                {
                    opcode: 'buttonRead',
                    blockType: BlockType.BOOLEAN,
                    text: '버튼([PIN]) 값',
                    arguments: {
                        PIN: {type: ArgumentType.STRING, menu: 'digitalPins', defaultValue: '4'}
                    }
                },
                '---',
                {
                    opcode: 'neoInit',
                    blockType: BlockType.COMMAND,
                    text: '네오픽셀 [PIN] 핀에 [COUNT] 개 연결',
                    arguments: {
                        PIN: {type: ArgumentType.STRING, menu: 'digitalPins', defaultValue: '6'},
                        COUNT: {type: ArgumentType.NUMBER, defaultValue: 1}
                    }
                },
                {
                    opcode: 'neoSet',
                    blockType: BlockType.COMMAND,
                    text: '네오픽셀 [INDEX] 번 LED를 R: [R] G: [G] B: [B] 색으로 켜기',
                    arguments: {
                        INDEX: {type: ArgumentType.NUMBER, defaultValue: 0},
                        R: {type: ArgumentType.NUMBER, defaultValue: 0},
                        G: {type: ArgumentType.NUMBER, defaultValue: 0},
                        B: {type: ArgumentType.NUMBER, defaultValue: 0}
                    }
                },
                {
                    opcode: 'neoAll',
                    blockType: BlockType.COMMAND,
                    text: '네오픽셀 [COUNT] 개의 LED를 R: [R] G: [G] B: [B] 색으로 켜기',
                    arguments: {
                        COUNT: {type: ArgumentType.NUMBER, defaultValue: 0},
                        R: {type: ArgumentType.NUMBER, defaultValue: 0},
                        G: {type: ArgumentType.NUMBER, defaultValue: 0},
                        B: {type: ArgumentType.NUMBER, defaultValue: 0}
                    }
                },
                {
                    opcode: 'neoOff',
                    blockType: BlockType.COMMAND,
                    text: '네오픽셀 끄기'
                },
                '---',
                {
                    opcode: 'mp3Init',
                    blockType: BlockType.COMMAND,
                    text: 'MP3 모듈 Rx: [RX] Tx: [TX] 연결하기',
                    arguments: {
                        RX: {type: ArgumentType.STRING, menu: 'digitalPins', defaultValue: '10'},
                        TX: {type: ArgumentType.STRING, menu: 'digitalPins', defaultValue: '11'}
                    }
                },
                {
                    opcode: 'mp3Volume',
                    blockType: BlockType.COMMAND,
                    text: 'MP3 볼륨을 [VOL] 로 설정하기 (0~30)',
                    arguments: {
                        VOL: {type: ArgumentType.NUMBER, defaultValue: 10}
                    }
                },
                {
                    opcode: 'mp3Play',
                    blockType: BlockType.COMMAND,
                    text: '[TRACK] 번째 MP3 실행',
                    arguments: {
                        TRACK: {type: ArgumentType.NUMBER, defaultValue: 1}
                    }
                },
                {
                    opcode: 'mp3Stop',
                    blockType: BlockType.COMMAND,
                    text: 'MP3 정지'
                },
                '---',
                {
                    opcode: 'servoUse',
                    blockType: BlockType.COMMAND,
                    text: '서보모터 [SERVO] [PIN] 핀 사용',
                    arguments: {
                        SERVO: {type: ArgumentType.STRING, menu: 'servos', defaultValue: '1'},
                        PIN: {type: ArgumentType.STRING, menu: 'digitalPins', defaultValue: '8'}
                    }
                },
                {
                    opcode: 'servoMove',
                    blockType: BlockType.COMMAND,
                    text: '서보모터 [SERVO] 각도 [ANGLE] 도로 이동',
                    arguments: {
                        SERVO: {type: ArgumentType.STRING, menu: 'servos', defaultValue: '1'},
                        ANGLE: {type: ArgumentType.NUMBER, defaultValue: 90}
                    }
                },
                {
                    opcode: 'motor1',
                    blockType: BlockType.COMMAND,
                    text: '모터(M1) EN [EN] IN1 [IN1] IN2 [IN2] 방향 [DIR], 속도 [SPEED] (0~255)',
                    arguments: {
                        EN: {type: ArgumentType.STRING, menu: 'digitalPins', defaultValue: '5'},
                        IN1: {type: ArgumentType.STRING, menu: 'digitalPins', defaultValue: '7'},
                        IN2: {type: ArgumentType.STRING, menu: 'digitalPins', defaultValue: '8'},
                        DIR: {type: ArgumentType.STRING, menu: 'motorDir', defaultValue: '1'},
                        SPEED: {type: ArgumentType.NUMBER, defaultValue: 0}
                    }
                },
                {
                    opcode: 'motor2',
                    blockType: BlockType.COMMAND,
                    text: '모터(M2) EN [EN] IN1 [IN1] IN2 [IN2] 방향 [DIR], 속도 [SPEED] (0~255)',
                    arguments: {
                        EN: {type: ArgumentType.STRING, menu: 'digitalPins', defaultValue: '6'},
                        IN1: {type: ArgumentType.STRING, menu: 'digitalPins', defaultValue: '12'},
                        IN2: {type: ArgumentType.STRING, menu: 'digitalPins', defaultValue: '13'},
                        DIR: {type: ArgumentType.STRING, menu: 'motorDir', defaultValue: '1'},
                        SPEED: {type: ArgumentType.NUMBER, defaultValue: 0}
                    }
                },
                '---',
                {
                    opcode: 'matrixInit',
                    blockType: BlockType.COMMAND,
                    text: '도트매트릭스 사용하기 Din: [DIN] CS: [CS] CLK: [CLK]',
                    arguments: {
                        DIN: {type: ArgumentType.STRING, menu: 'digitalPins', defaultValue: '6'},
                        CS: {type: ArgumentType.STRING, menu: 'digitalPins', defaultValue: '7'},
                        CLK: {type: ArgumentType.STRING, menu: 'digitalPins', defaultValue: '8'}
                    }
                },
                {
                    opcode: 'matrixBright',
                    blockType: BlockType.COMMAND,
                    text: '도트매트릭스를 밝기 [LEVEL] 로 설정 (0 ~ 15)',
                    arguments: {
                        LEVEL: {type: ArgumentType.NUMBER, defaultValue: 8}
                    }
                },
                {
                    opcode: 'matrixShow',
                    blockType: BlockType.COMMAND,
                    text: '[PATTERN] 표시하기',
                    arguments: {
                        PATTERN: {
                            type: ArgumentType.MATRIX8,
                            defaultValue:
                                '0110011011111111111111111111111101111110001111000001100000000000'
                        }
                    }
                },
                {
                    opcode: 'matrixOff',
                    blockType: BlockType.COMMAND,
                    text: '도트매트릭스 끄기'
                }
            ],
            menus: {
                pinState: {
                    acceptReporters: true,
                    items: [
                        {text: '켜기', value: '1'},
                        {text: '끄기', value: '0'}
                    ]
                },
                digitalPins: {
                    acceptReporters: false,
                    items: digitalPinItems()
                },
                analogPins: {
                    acceptReporters: false,
                    items: analogPinItems()
                },
                lcdAddr: {
                    acceptReporters: false,
                    items: [
                        {text: '0x27', value: '0x27'},
                        {text: '0x3F', value: '0x3F'}
                    ]
                },
                lcdRow: {
                    acceptReporters: false,
                    items: [
                        {text: '0', value: '0'},
                        {text: '1', value: '1'}
                    ]
                },
                lcdCol: {
                    acceptReporters: false,
                    items: Array.from({length: 16}, (_, i) => ({text: String(i), value: String(i)}))
                },
                btBaud: {
                    acceptReporters: false,
                    items: ['9600', '19200', '38400', '57600', '115200']
                        .map(baud => ({text: baud, value: baud}))
                },
                notes: {
                    acceptReporters: false,
                    items: [
                        {text: '도', value: '262'},
                        {text: '#도', value: '277'},
                        {text: '레', value: '294'},
                        {text: '#레', value: '311'},
                        {text: '미', value: '330'},
                        {text: '파', value: '349'},
                        {text: '#파', value: '370'},
                        {text: '솔', value: '392'},
                        {text: '#솔', value: '415'},
                        {text: '라', value: '440'},
                        {text: '#라', value: '466'},
                        {text: '시', value: '494'},
                        {text: '높은도', value: '523'}
                    ]
                },
                servos: {
                    acceptReporters: false,
                    items: [1, 2, 3, 4].map(n => ({text: `서보${n}`, value: String(n)}))
                },
                motorDir: {
                    acceptReporters: false,
                    items: [
                        {text: '시계방향', value: '1'},
                        {text: '반시계방향', value: '0'}
                    ]
                }
            }
        };
    }

    whenStart () {
        return this._started;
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

    digitalWrite (args) {
        const pin = clamp(args.PIN, 2, 19);
        const state = Cast.toString(args.STATE) === '0' ? 0 : 1;
        return this.bus.send(`DWRITE:${pin}:${state}`);
    }

    servoWrite (args) {
        const pin = clamp(args.PIN, 2, 19);
        const angle = clamp(args.ANGLE, 0, 180);
        return this.bus.send(`SERVO:${pin}:${angle}`);
    }

    analogRead (args) {
        const pin = clamp(args.PIN, 0, 5);
        return this.bus.request(String(pin), `AREAD:${pin}`);
    }

    lcdInit (args) {
        return this.bus.send(`LCD_INIT:${Cast.toString(args.ADDR)}`);
    }

    lcdCursor (args) {
        return this.bus.send(`LCD_CURSOR:${clamp(args.ROW, 0, 1)}:${clamp(args.COL, 0, 15)}`);
    }

    lcdText (args) {
        const text = Cast.toString(args.TEXT).replace(/[\r\n]/g, ' ');
        return this.bus.send(`LCD_TEXT:${text}`);
    }

    lcdNumber (args) {
        return this.bus.send(`LCD_NUM:${Cast.toNumber(args.NUM)}`);
    }

    lcdClear () {
        return this.bus.send('LCD_CLEAR');
    }

    dhtTemp (args) {
        const pin = clamp(args.PIN, 2, 13);
        return this.bus.request(`DHT_TEMP_${pin}`, `DHT_TEMP:${pin}`, 1500);
    }

    dhtHumi (args) {
        const pin = clamp(args.PIN, 2, 13);
        return this.bus.request(`DHT_HUMI_${pin}`, `DHT_HUMI:${pin}`, 1500);
    }

    ultraSetup (args) {
        return this.bus.send(`ULTRA_SETUP:${clamp(args.TRIG, 2, 13)}:${clamp(args.ECHO, 2, 13)}`);
    }

    ultraDistance () {
        return this.bus.request('ULTRA', 'ULTRA_DIST', 1000);
    }

    btSetup (args) {
        return this.bus.send(
            `BT_SETUP:${clamp(args.RX, 2, 13)}:${clamp(args.TX, 2, 13)}:${clamp(args.BAUD, 1200, 115200)}`);
    }

    btName (args) {
        const name = Cast.toString(args.NAME).replace(/[\r\n]/g, '');
        return this.bus.send(`BT_NAME:${name}`);
    }

    whenBtReceived (args, util) {
        // Consume each message per hat block so multiple hats all fire.
        const hatKey = util && util.thread && util.thread.topBlock ?
            `${util.target.id}:${util.thread.topBlock}` : 'bt';
        if (typeof this._lastBtSeq[hatKey] === 'undefined') {
            this._lastBtSeq[hatKey] = this.bus.btSeq;
            return false;
        }
        if (this.bus.btSeq !== this._lastBtSeq[hatKey]) {
            this._lastBtSeq[hatKey] = this.bus.btSeq;
            return true;
        }
        return false;
    }

    btRead () {
        return this.bus.btValue;
    }

    btSend (args) {
        return this.bus.send(`BT_SEND:${Cast.toNumber(args.VALUE)}`);
    }

    buzzer (args) {
        const pin = clamp(args.PIN, 2, 13);
        const freq = clamp(args.NOTE, 31, 8000);
        const beats = Math.max(0.1, Cast.toNumber(args.BEATS));
        return this.bus.send(`BUZZER:${pin}:${freq}:${beats}`);
    }

    rgbLed (args) {
        return this.bus.send(
            `RGB:${clamp(args.R, 0, 255)}:${clamp(args.G, 0, 255)}:${clamp(args.B, 0, 255)}:` +
            `${clamp(args.RPIN, 2, 13)}:${clamp(args.GPIN, 2, 13)}:${clamp(args.BPIN, 2, 13)}`);
    }

    led6On (args) {
        return this.bus.send(`DWRITE:${clamp(args.PIN, 2, 13)}:1`);
    }

    led6Off (args) {
        return this.bus.send(`DWRITE:${clamp(args.PIN, 2, 13)}:0`);
    }

    soilRead (args) {
        const pin = clamp(args.PIN, 0, 5);
        return this.bus.request(String(pin), `AREAD:${pin}`);
    }

    lightRead (args) {
        const pin = clamp(args.PIN, 0, 5);
        return this.bus.request(String(pin), `AREAD:${pin}`);
    }

    async buttonRead (args) {
        const pin = clamp(args.PIN, 2, 13);
        const value = await this.bus.request(`BUTTON_${pin}`, `BUTTON:${pin}`);
        return value > 0;
    }

    neoInit (args) {
        return this.bus.send(`NEO_INIT:${clamp(args.COUNT, 1, 300)}:${clamp(args.PIN, 2, 13)}`);
    }

    neoSet (args) {
        return this.bus.send(
            `NEO_SET:${clamp(args.INDEX, 0, 299)}:${clamp(args.R, 0, 255)}:` +
            `${clamp(args.G, 0, 255)}:${clamp(args.B, 0, 255)}`);
    }

    neoAll (args) {
        return this.bus.send(
            `NEO_ALL:${clamp(args.COUNT, 0, 300)}:${clamp(args.R, 0, 255)}:` +
            `${clamp(args.G, 0, 255)}:${clamp(args.B, 0, 255)}`);
    }

    neoOff () {
        return this.bus.send('NEO_OFF');
    }

    mp3Init (args) {
        return this.bus.send(`MP3_INIT:${clamp(args.RX, 2, 13)}:${clamp(args.TX, 2, 13)}`);
    }

    mp3Volume (args) {
        return this.bus.send(`MP3_VOL:${clamp(args.VOL, 0, 30)}`);
    }

    mp3Play (args) {
        return this.bus.send(`MP3_PLAY:${clamp(args.TRACK, 1, 9999)}`);
    }

    mp3Stop () {
        return this.bus.send('MP3_STOP');
    }

    servoUse (args) {
        return this.bus.send(`SERVO_USE:${clamp(args.SERVO, 1, 4)}:${clamp(args.PIN, 2, 13)}`);
    }

    servoMove (args) {
        return this.bus.send(`SERVO_N:${clamp(args.SERVO, 1, 4)}:${clamp(args.ANGLE, 0, 180)}`);
    }

    motor1 (args) {
        return this.bus.send(
            `MOTOR:1:${clamp(args.DIR, 0, 1)}:${clamp(args.SPEED, 0, 255)}:` +
            `${clamp(args.EN, 2, 13)}:${clamp(args.IN1, 2, 13)}:${clamp(args.IN2, 2, 13)}`);
    }

    motor2 (args) {
        return this.bus.send(
            `MOTOR:2:${clamp(args.DIR, 0, 1)}:${clamp(args.SPEED, 0, 255)}:` +
            `${clamp(args.EN, 2, 13)}:${clamp(args.IN1, 2, 13)}:${clamp(args.IN2, 2, 13)}`);
    }

    matrixInit (args) {
        return this.bus.send(
            `MATRIX_INIT:${clamp(args.DIN, 2, 13)}:${clamp(args.CS, 2, 13)}:${clamp(args.CLK, 2, 13)}`);
    }

    matrixBright (args) {
        return this.bus.send(`MATRIX_BRIGHT:${clamp(args.LEVEL, 0, 15)}`);
    }

    matrixShow (args) {
        // Matrix field value is 64 chars; older projects stored comma rows.
        const raw = Cast.toString(args.PATTERN).replace(/[^01,]/g, '');
        const rows = raw.includes(',') ? raw.split(',') :
            (raw.padEnd(64, '0').match(/.{8}/g) || []);
        const pattern = rows.slice(0, 8)
            .map(row => row.padEnd(8, '0').slice(0, 8))
            .join(',');
        return this.bus.send(`MATRIX_SHOW:${pattern}`);
    }

    matrixOff () {
        return this.bus.send('MATRIX_OFF');
    }
}

module.exports = SejongLabArduinoBlocks;
