const ArgumentType = require('../../extension-support/argument-type');
const BlockType = require('../../extension-support/block-type');
const Cast = require('../../util/cast');
const formatMessage = require('format-message');
const {getSerialBus} = require('../sejonglab_arduino/serial-bus');

/**
 * SejongLab micro:bit V2 extension.
 *
 * Blocks follow the Mind+ micro:bit block set, all labels in Korean.
 * Unlike the stock Scratch micro:bit extension (BLE / Scratch Link,
 * V1 oriented), this extension targets micro:bit V2 over USB Web Serial
 * realtime protocol: the board runs the SejongLab MicroPython firmware
 * (firmware/sejonglab_microbit in this repo) at 115200 baud with MB_
 * prefixed text commands, including V2-only features (built-in speaker,
 * microphone sound level/events, logo touch sensor). Numeric replies use
 * SENSOR:<key>:<value>, string replies VALUE:<key>:<text>, hat events
 * EVENT:<key>:<value>. The connection is shared with the editor UI
 * through the serial bus.
 */
const pinItems = () => [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 19, 20]
    .map(pin => ({text: `P${pin}`, value: String(pin)}));

const clamp = (value, min, max) => Math.max(min, Math.min(max, Math.round(Cast.toNumber(value))));
const clean = value => Cast.toString(value).replace(/[\r\n]/g, ' ');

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

const menuItems = pairs => pairs.map(([text, value]) => ({text, value: typeof value === 'undefined' ? text : value}));

class SejongLabMicrobitBlocks {
    constructor (runtime) {
        this.runtime = runtime;
        this.bus = getSerialBus();
        this._started = false;
        this._lastSeq = {};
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
            id: 'sejongMicrobit',
            name: formatMessage({
                id: 'sejongMicrobit.categoryName',
                default: '세종랩 마이크로비트 V2',
                description: 'Label for the SejongLab micro:bit extension category'
            }),
            color1: '#E8590C',
            color2: '#D9480F',
            color3: '#A61E00',
            subcategoryPrefix: '마이크로비트',
            subcategories: ['연결', '이벤트', '핀', '시리얼', '시스템', '매트릭스', '음악', '온보드 센서', '무선 통신'],
            blocks: [
                cmd('connect', '마이크로비트 V2 연결하기'),
                cmd('disconnect', '마이크로비트 V2 연결 끊기'),
                bool('isConnected', '마이크로비트 V2 연결됨?'),
                '---',
                hat('whenStart', '마이크로비트 V2 메인 프로그램 시작 (업로드 모드)'),
                hat('whenButton', '버튼 [BTN]가 눌렸을 때', {BTN: menuArg('buttons', 'A')}),
                hat('whenPinConnected', '포트 [PIN]가 연결됐을 때', {
                    PIN: {type: ArgumentType.STRING, menu: 'touchPins', defaultValue: '0'}
                }),
                hat('whenGesture', '로고가 [POSE]일 때', {POSE: menuArg('gestures', 'face up')}),
                hat('whenLogoTouched', '로고가 터치됐을 때(V2)'),
                hat('whenSound', '소리가 [LEVEL] 감지됐을 때(V2)', {
                    LEVEL: menuArg('soundLevels', 'loud')
                }),
                '---',
                cmd('pinMode', '핀 [PIN] 모드 [MODE] 설정', {
                    PIN: pinArg(0),
                    MODE: menuArg('pinModes', 'OUTPUT')
                }),
                rep('digitalRead', '디지털핀 [PIN] 읽기', {PIN: pinArg(0)}),
                rep('analogRead', '아날로그핀 [PIN] 읽기', {PIN: pinArg(0)}),
                cmd('digitalWrite', '디지털핀 [PIN] 출력 [LEVEL] 레벨 설정하기', {
                    PIN: pinArg(0),
                    LEVEL: menuArg('levels', '0')
                }),
                cmd('analogWrite', '아날로그핀 [PIN] 출력 [VALUE] 설정하기', {
                    PIN: pinArg(0),
                    VALUE: numArg(666)
                }),
                '---',
                cmd('serialWrite', '시리얼포트 [MODE] 출력 [TEXT] 줄 [NEWLINE]', {
                    MODE: menuArg('writeModes', '문자열'),
                    TEXT: strArg('안녕'),
                    NEWLINE: menuArg('newlineModes', '바꾸기')
                }),
                bool('serialAvailable', '시리얼포트에 읽을 데이터가 있습니까?'),
                rep('serialRead', '시리얼포트 데이터 읽기'),
                rep('serialReadInt', '시리얼 포트에서 [MODE] 읽기', {
                    MODE: menuArg('readModes', '정수')
                }),
                rep('toFixed', '[NUM] 소수점 [DIGITS] 자리 유지', {
                    NUM: numArg(123.123),
                    DIGITS: numArg(0)
                }),
                cmd('serialBaud', '시리얼포트 전송률을 [BAUD] 설정하기', {
                    BAUD: menuArg('bauds', '9600')
                }),
                '---',
                rep('millis', '시스템 운영 시간(ms)'),
                '---',
                cmd('matrixShow', '[PATTERN] 보여주기', {
                    PATTERN: {type: ArgumentType.MATRIX, defaultValue: '0101011111111110111000100'}
                }),
                cmd('matrixText', '문자 표시하기 [TEXT]', {TEXT: strArg('Hello!')}),
                cmd('matrixNumber', '숫자 [NUM] 표시하기', {NUM: numArg(123)}),
                cmd('matrixStop', '애니메이션 중지'),
                cmd('matrixPixel', '[STATE] 좌표 x: [X], y: [Y]', {
                    STATE: menuArg('pixelStates', '1'),
                    X: menuArg('coords', '0'),
                    Y: menuArg('coords', '0')
                }),
                cmd('matrixBrightness', '밝기 [LEVEL] 설정', {
                    LEVEL: menuArg('brightness', '9')
                }),
                cmd('matrixEnable', 'LED 매트릭스 [STATE]', {
                    STATE: menuArg('enableStates', '1')
                }),
                cmd('matrixClear', '모든 도트 매트릭스 제거하기'),
                '---',
                cmd('musicPlay', '포트 [PIN] 백그라운드 음악 [SONG] 재생', {
                    PIN: {type: ArgumentType.STRING, menu: 'musicPins', defaultValue: 'speaker'},
                    SONG: menuArg('songs', 'DADADADUM')
                }),
                cmd('musicPlayWait', '포트 [PIN] 사운드 [SONG] 끝날 때까지 재생', {
                    PIN: {type: ArgumentType.STRING, menu: 'musicPins', defaultValue: 'speaker'},
                    SONG: menuArg('songs', 'DADADADUM')
                }),
                cmd('notePlay', '포트 [PIN] 음표 [NOTE] 비트 [BEATS] 재생', {
                    PIN: {type: ArgumentType.STRING, menu: 'musicPins', defaultValue: 'speaker'},
                    NOTE: menuArg('notes', 'c3'),
                    BEATS: menuArg('beats', '1')
                }),
                cmd('bpmChange', 'BPM을 [DELTA] 바꾸기', {DELTA: numArg(20)}),
                cmd('bpmSet', 'BPM을 [BPM] 설정하기', {BPM: numArg(120)}),
                cmd('musicStop', '배경 재생 정지'),
                cmd('volumeSet', '음량 [VOL] 설정하기', {VOL: numArg(255)}),
                rep('bpmRead', 'BPM'),
                '---',
                bool('buttonPressed', '버튼 [BTN]이 눌렸습니까?', {BTN: menuArg('buttons', 'A')}),
                bool('pinTouched', '핀 [PIN]이 연결됐습니까?', {
                    PIN: {type: ArgumentType.STRING, menu: 'touchPins', defaultValue: '0'}
                }),
                bool('gestureIs', '현재 상태 [POSE]는?', {POSE: menuArg('gestures', 'face up')}),
                rep('lightLevel', '주변 조도 읽어내기'),
                rep('compassHeading', '나침반 방향(°) 읽기'),
                rep('temperature', '온도값(°C) 읽기'),
                rep('acceleration', '가속도 값 [AXIS] 읽기(mg)', {AXIS: menuArg('axes', 'x')}),
                rep('magnetic', '자력계 값 [AXIS] 읽기(µT)', {AXIS: menuArg('axes', 'x')}),
                cmd('compassCalibrate', '나침반 보정'),
                rep('soundLevel', '소리 레벨 가져오기(V2)'),
                bool('logoTouched', '로고가 터치됐습니까?(V2)'),
                '---',
                cmd('radioGroup', '오프라인 채널을 [GROUP]로 설정하기', {GROUP: numArg(7)}),
                cmd('radioEnable', '[STATE] 오프라인 통신', {
                    STATE: menuArg('radioStates', '1')
                }),
                cmd('radioSend', '오프라인으로 [TEXT] 전송하기', {TEXT: strArg('안녕')}),
                hat('whenRadio', '오프라인 데이터를 수신할 때'),
                rep('radioValue', '수신한 데이터 값')
            ],
            menus: {
                pins: {acceptReporters: false, items: pinItems()},
                touchPins: {
                    acceptReporters: false,
                    items: menuItems([['P0', '0'], ['P1', '1'], ['P2', '2']])
                },
                musicPins: {
                    acceptReporters: false,
                    items: menuItems([
                        ['내장 스피커(V2)', 'speaker'], ['P0', '0'], ['P1', '1'], ['P2', '2']
                    ])
                },
                soundLevels: {
                    acceptReporters: false,
                    items: menuItems([['크게', 'loud'], ['조용하게', 'quiet']])
                },
                buttons: {acceptReporters: false, items: menuItems([['A'], ['B'], ['A+B', 'AB']])},
                gestures: {
                    acceptReporters: false,
                    items: menuItems([
                        ['위로 향하게', 'face up'],
                        ['아래로 향하게', 'face down'],
                        ['로고가 위로 향하게', 'logo up'],
                        ['로고가 아래로 향하게', 'logo down'],
                        ['왼쪽으로 기울임', 'tilt left'],
                        ['오른쪽으로 기울임', 'tilt right'],
                        ['흔들림', 'shake'],
                        ['자유낙하', 'freefall'],
                        ['3g 충격', '3g'],
                        ['6g 충격', '6g'],
                        ['8g 충격', '8g']
                    ])
                },
                pinModes: {
                    acceptReporters: false,
                    items: menuItems([
                        ['출력', 'OUTPUT'],
                        ['입력', 'INPUT'],
                        ['풀업 입력', 'INPUT_PULLUP'],
                        ['풀다운 입력', 'INPUT_PULLDOWN']
                    ])
                },
                levels: {
                    acceptReporters: false,
                    items: menuItems([['낮은', '0'], ['높은', '1']])
                },
                writeModes: {
                    acceptReporters: false,
                    items: menuItems([['문자열'], ['숫자']])
                },
                readModes: {
                    acceptReporters: false,
                    items: menuItems([['정수'], ['문자열']])
                },
                newlineModes: {
                    acceptReporters: false,
                    items: menuItems([['바꾸기'], ['바꾸지 않기']])
                },
                bauds: {
                    acceptReporters: false,
                    items: menuItems([['9600'], ['115200'], ['57600'], ['38400'], ['19200']])
                },
                coords: {
                    acceptReporters: false,
                    items: menuItems([['0'], ['1'], ['2'], ['3'], ['4']])
                },
                pixelStates: {
                    acceptReporters: false,
                    items: menuItems([['켜기', '1'], ['끄기', '0']])
                },
                brightness: {
                    acceptReporters: false,
                    items: menuItems([['0'], ['1'], ['2'], ['3'], ['4'], ['5'], ['6'], ['7'], ['8'], ['9']])
                },
                enableStates: {
                    acceptReporters: false,
                    items: menuItems([['활성화', '1'], ['비활성화', '0']])
                },
                radioStates: {
                    acceptReporters: false,
                    items: menuItems([['열기', '1'], ['닫기', '0']])
                },
                songs: {
                    acceptReporters: false,
                    items: menuItems([
                        ['다다다덤', 'DADADADUM'],
                        ['엔터테이너', 'ENTERTAINER'],
                        ['프렐류드', 'PRELUDE'],
                        ['환희의 송가', 'ODE'],
                        ['냥캣', 'NYAN'],
                        ['벨소리', 'RINGTONE'],
                        ['펑크', 'FUNK'],
                        ['블루스', 'BLUES'],
                        ['생일 축하', 'BIRTHDAY'],
                        ['결혼 행진곡', 'WEDDING'],
                        ['장송 행진곡', 'FUNERAL'],
                        ['펀치라인', 'PUNCHLINE'],
                        ['파이썬', 'PYTHON'],
                        ['배디', 'BADDY'],
                        ['추격', 'CHASE'],
                        ['바딩', 'BA_DING'],
                        ['와와와와', 'WAWAWAWAA'],
                        ['점프 업', 'JUMP_UP'],
                        ['점프 다운', 'JUMP_DOWN'],
                        ['파워 업', 'POWER_UP'],
                        ['파워 다운', 'POWER_DOWN']
                    ])
                },
                notes: {
                    acceptReporters: false,
                    items: menuItems([
                        ['낮은 도(C3)', 'c3'], ['낮은 도#(C#3)', 'c#3'],
                        ['낮은 레(D3)', 'd3'], ['낮은 레#(D#3)', 'd#3'],
                        ['낮은 미(E3)', 'e3'], ['낮은 파(F3)', 'f3'],
                        ['낮은 파#(F#3)', 'f#3'], ['낮은 솔(G3)', 'g3'],
                        ['낮은 솔#(G#3)', 'g#3'], ['낮은 라(A3)', 'a3'],
                        ['낮은 라#(A#3)', 'a#3'], ['낮은 시(B3)', 'b3'],
                        ['가운데 도(C4)', 'c4'], ['가운데 레(D4)', 'd4'],
                        ['가운데 미(E4)', 'e4'], ['가운데 파(F4)', 'f4'],
                        ['가운데 솔(G4)', 'g4'], ['가운데 라(A4)', 'a4'],
                        ['가운데 시(B4)', 'b4'], ['높은 도(C5)', 'c5']
                    ])
                },
                beats: {
                    acceptReporters: false,
                    items: menuItems([['1'], ['2'], ['4'], ['1/2'], ['1/4'], ['1/8'], ['1/16']])
                },
                axes: {
                    acceptReporters: false,
                    items: menuItems([['x'], ['y'], ['z']])
                }
            }
        };
    }

    _eventFired (key, wantValue, util) {
        const event = this.bus.events[key];
        if (!event) return false;
        // Consume each event per hat block, not per event key: hats that
        // watch different values of one stream (e.g. loud vs quiet) would
        // otherwise swallow each other's transitions.
        const hatKey = util && util.thread && util.thread.topBlock ?
            `${util.target.id}:${util.thread.topBlock}` : `${key}:${wantValue}`;
        // Count events carrying the wanted value: two transitions
        // arriving between polls must not collapse into the latest one.
        const valueSeq = (wantValue === null || typeof wantValue === 'undefined' || !event.valueSeqs) ?
            event.seq : (event.valueSeqs[wantValue] || 0);
        if (this._lastSeq[hatKey] === valueSeq) return false;
        this._lastSeq[hatKey] = valueSeq;
        return valueSeq > 0;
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

    whenButton (args, util) {
        return this._eventFired(`MB_BUTTON_${Cast.toString(args.BTN)}`, '1', util);
    }

    whenPinConnected (args, util) {
        return this._eventFired(`MB_TOUCH_P${clamp(args.PIN, 0, 2)}`, '1', util);
    }

    whenGesture (args, util) {
        return this._eventFired('MB_GESTURE', Cast.toString(args.POSE), util);
    }

    whenLogoTouched (args, util) {
        return this._eventFired('MB_LOGO', '1', util);
    }

    whenSound (args, util) {
        return this._eventFired('MB_SOUND_EVENT', Cast.toString(args.LEVEL), util);
    }

    pinMode (args) {
        return this.bus.send(`MB_PIN_MODE:${clamp(args.PIN, 0, 20)}:${Cast.toString(args.MODE)}`);
    }

    digitalRead (args) {
        const pin = clamp(args.PIN, 0, 20);
        return this.bus.request(`MB_DREAD_${pin}`, `MB_DREAD:${pin}`);
    }

    analogRead (args) {
        const pin = clamp(args.PIN, 0, 20);
        return this.bus.request(`MB_AREAD_${pin}`, `MB_AREAD:${pin}`);
    }

    digitalWrite (args) {
        return this.bus.send(`MB_DWRITE:${clamp(args.PIN, 0, 20)}:${Cast.toString(args.LEVEL) === '1' ? 1 : 0}`);
    }

    analogWrite (args) {
        return this.bus.send(`MB_PWM:${clamp(args.PIN, 0, 20)}:${clamp(args.VALUE, 0, 1023)}`);
    }

    serialWrite (args) {
        const newline = Cast.toString(args.NEWLINE) === '바꾸기' ? 1 : 0;
        return this.bus.send(
            `MB_SERIAL_WRITE:${Cast.toString(args.MODE)}:${newline}:${clean(args.TEXT)}`);
    }

    async serialAvailable () {
        const value = await this.bus.request('MB_SERIAL_AVAIL', 'MB_SERIAL_AVAIL');
        return value > 0;
    }

    serialRead () {
        return this.bus.requestText('MB_SERIAL_DATA', 'MB_SERIAL_READ');
    }

    serialReadInt (args) {
        if (Cast.toString(args.MODE) === '문자열') return this.serialRead();
        return this.bus.request('MB_SERIAL_INT', 'MB_SERIAL_READ_INT');
    }

    toFixed (args) {
        return Cast.toNumber(args.NUM).toFixed(clamp(args.DIGITS, 0, 10));
    }

    serialBaud (args) {
        return this.bus.send(`MB_SERIAL_BAUD:${clamp(args.BAUD, 1200, 115200)}`);
    }

    millis () {
        return this.bus.request('MB_MILLIS', 'MB_MILLIS');
    }

    matrixShow (args) {
        // Matrix field value is 25 chars; older projects stored comma rows.
        const raw = Cast.toString(args.PATTERN).replace(/[^0-9,]/g, '');
        const rows = raw.includes(',') ? raw.split(',') :
            (raw.padEnd(25, '0').match(/.{5}/g) || []);
        const pattern = rows.slice(0, 5)
            .map(row => row.padEnd(5, '0').slice(0, 5))
            .join(',');
        return this.bus.send(`MB_MATRIX_SHOW:${pattern}`);
    }

    matrixText (args) {
        return this.bus.send(`MB_MATRIX_TEXT:${clean(args.TEXT)}`);
    }

    matrixNumber (args) {
        return this.bus.send(`MB_MATRIX_NUMBER:${Cast.toNumber(args.NUM)}`);
    }

    matrixStop () {
        return this.bus.send('MB_MATRIX_STOP');
    }

    matrixPixel (args) {
        return this.bus.send(
            `MB_MATRIX_PIXEL:${clamp(args.X, 0, 4)}:${clamp(args.Y, 0, 4)}:` +
            `${Cast.toString(args.STATE) === '1' ? 1 : 0}`);
    }

    matrixBrightness (args) {
        return this.bus.send(`MB_MATRIX_BRIGHT:${clamp(args.LEVEL, 0, 9)}`);
    }

    matrixEnable (args) {
        return this.bus.send(`MB_MATRIX_ENABLE:${Cast.toString(args.STATE) === '1' ? 1 : 0}`);
    }

    matrixClear () {
        return this.bus.send('MB_MATRIX_CLEAR');
    }

    _musicPin (args) {
        return Cast.toString(args.PIN) === 'speaker' ? 'speaker' : clamp(args.PIN, 0, 2);
    }

    musicPlay (args) {
        return this.bus.send(`MB_MUSIC:${this._musicPin(args)}:${clean(args.SONG)}:0`);
    }

    musicPlayWait (args) {
        return this.bus.send(`MB_MUSIC:${this._musicPin(args)}:${clean(args.SONG)}:1`);
    }

    notePlay (args) {
        return this.bus.send(
            `MB_NOTE:${this._musicPin(args)}:${clean(args.NOTE)}:${Cast.toString(args.BEATS)}`);
    }

    bpmChange (args) {
        return this.bus.send(`MB_BPM_CHANGE:${clamp(args.DELTA, -500, 500)}`);
    }

    bpmSet (args) {
        return this.bus.send(`MB_BPM_SET:${clamp(args.BPM, 1, 1000)}`);
    }

    musicStop () {
        return this.bus.send('MB_MUSIC_STOP');
    }

    volumeSet (args) {
        return this.bus.send(`MB_VOLUME:${clamp(args.VOL, 0, 255)}`);
    }

    bpmRead () {
        return this.bus.request('MB_BPM', 'MB_BPM_READ');
    }

    async buttonPressed (args) {
        const btn = Cast.toString(args.BTN);
        const value = await this.bus.request(`MB_BUTTON_${btn}`, `MB_BUTTON:${btn}`);
        return value > 0;
    }

    async pinTouched (args) {
        const pin = clamp(args.PIN, 0, 2);
        const value = await this.bus.request(`MB_TOUCH_P${pin}`, `MB_TOUCH:${pin}`);
        return value > 0;
    }

    async gestureIs (args) {
        const pose = Cast.toString(args.POSE);
        const value = await this.bus.request(`MB_GESTURE_IS_${pose}`, `MB_GESTURE_IS:${pose}`, 1000);
        return value > 0;
    }

    lightLevel () {
        return this.bus.request('MB_LIGHT', 'MB_LIGHT', 1000);
    }

    compassHeading () {
        return this.bus.request('MB_COMPASS', 'MB_COMPASS', 1000);
    }

    temperature () {
        return this.bus.request('MB_TEMP', 'MB_TEMP', 1000);
    }

    acceleration (args) {
        const axis = Cast.toString(args.AXIS);
        return this.bus.request(`MB_ACCEL_${axis}`, `MB_ACCEL:${axis}`, 1000);
    }

    magnetic (args) {
        const axis = Cast.toString(args.AXIS);
        return this.bus.request(`MB_MAG_${axis}`, `MB_MAG:${axis}`, 1000);
    }

    compassCalibrate () {
        return this.bus.send('MB_COMPASS_CALIBRATE');
    }

    soundLevel () {
        return this.bus.request('MB_SOUND', 'MB_SOUND', 1000);
    }

    async logoTouched () {
        const value = await this.bus.request('MB_LOGO', 'MB_LOGO', 1000);
        return value > 0;
    }

    radioGroup (args) {
        return this.bus.send(`MB_RADIO_GROUP:${clamp(args.GROUP, 0, 255)}`);
    }

    radioEnable (args) {
        return this.bus.send(`MB_RADIO_ON:${Cast.toString(args.STATE) === '1' ? 1 : 0}`);
    }

    radioSend (args) {
        return this.bus.send(`MB_RADIO_SEND:${clean(args.TEXT)}`);
    }

    whenRadio (args, util) {
        return this._eventFired('MB_RADIO', null, util);
    }

    radioValue () {
        const event = this.bus.events.MB_RADIO;
        return event ? event.value : '';
    }
}

module.exports = SejongLabMicrobitBlocks;
