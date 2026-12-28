const ArgumentType = require('../../extension-support/argument-type');
const BlockType = require('../../extension-support/block-type');
const Cast = require('../../util/cast');
const formatMessage = require('format-message');
const {getSerialBus} = require('../sejonglab_arduino/serial-bus');

/**
 * SejongLab ESP32-S3 extension.
 *
 * Block set follows the UNIHIKER K10 style categories (serial, pins,
 * system, screen, sensors, LED, audio, AI) for a generic ESP32-S3-WROOM-1
 * board running the SejongLab ESP32-S3 firmware
 * (firmware/sejonglab_esp32s3 in this repo). Commands are newline-terminated
 * text at 115200 baud with an ESP32_ prefix; numeric replies use
 * SENSOR:<key>:<value>, string replies VALUE:<key>:<text>, hat events
 * EVENT:<key>:<value>. Screen/camera/AI/audio/TF features need matching
 * board hardware; the firmware answers UNSUPPORTED:<command> otherwise.
 * The connection is shared with the editor UI through the serial bus.
 */
const pinItems = () => {
    const items = [];
    for (let pin = 0; pin <= 21; pin++) {
        items.push({text: `P${pin}`, value: String(pin)});
    }
    return items;
};

const clamp = (value, min, max) => Math.max(min, Math.min(max, Math.round(Cast.toNumber(value))));
const clean = value => Cast.toString(value).replace(/[\r\n:]/g, ' ');
const color = value => Cast.toString(value).replace(/[^#0-9a-fA-F]/g, '') || '#0000ff';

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
const pinArg = defaultValue => ({type: ArgumentType.STRING, menu: 'pins', defaultValue: String(defaultValue)});
const numArg = defaultValue => ({type: ArgumentType.NUMBER, defaultValue});
const strArg = defaultValue => ({type: ArgumentType.STRING, defaultValue});
const menuArg = (menu, defaultValue) => ({type: ArgumentType.STRING, menu, defaultValue});
const colorArg = defaultValue => ({type: ArgumentType.COLOR, defaultValue});

// Board support for palette filtering. The block set is shared, but each
// firmware variant only drives the hardware its board actually has
// (see README-SEJONGLAB.md "ESP32-S3 펌웨어"). Blocks not listed here work
// on every board; the runtime hides the rest from the palette only, so
// blocks already in the workspace keep working.
const K10_ONLY = [
    'screenInit', 'cameraShow', 'screenBg', 'screenFlush', 'screenClear',
    'screenLocalImage', 'screenTfImage', 'cameraSave', 'screenTextLine',
    'screenClearLine', 'screenText', 'screenPoint', 'screenLineWidth',
    'screenLine', 'screenCircle', 'screenRect', 'screenQr', 'screenQrClear',
    'gesture', 'ambientLight', 'acceleration',
    'musicPlay', 'musicStop', 'notePlay', 'tfAudioPlay', 'tfAudioStop',
    'audioRecord',
    'aiMode', 'aiDetected', 'faceAttr', 'faceLearn', 'faceRecognize',
    'faceDone', 'faceId', 'faceDelete', 'faceDeleteAll', 'petFaceAttr',
    'qrRead', 'motionSensitivity', 'speechSetup', 'speechCommandAdd',
    'speechCommandDetected', 'speechAwake', 'ttsSpeed', 'ttsSpeak'
];
// XIAO Sense and K10 have microphones; generic/camera boards do not.
const MIC_BOARDS = ['k10', 'xiao'];

const boardSupport = () => {
    const blocks = {};
    for (const opcode of K10_ONLY) blocks[opcode] = ['k10'];
    blocks.soundLevel = MIC_BOARDS;
    return {
        // Shared with the GUI board selector (board-select.jsx).
        storageKey: 'sejonglab.esp32s3.board',
        defaultBoard: 'all',
        blocks
    };
};

class SejongLabEsp32S3Blocks {
    constructor (runtime) {
        this.runtime = runtime;
        this.bus = getSerialBus();
        this._lastButtonSeq = {};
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
            id: 'sejongEsp32S3',
            name: formatMessage({
                id: 'sejongEsp32S3.categoryName',
                default: '세종랩 ESP32-S3',
                description: 'Label for the SejongLab ESP32-S3 extension category'
            }),
            color1: '#4C35E8',
            color2: '#3D2BC4',
            color3: '#2E20A0',
            subcategoryPrefix: 'ESP32-S3',
            boardSupport: boardSupport(),
            subcategories: ['연결', '시리얼', '핀', '시스템', '화면', '센서', 'LED', '오디오', 'AI'],
            blocks: [
                cmd('connect', 'ESP32-S3 연결하기'),
                cmd('disconnect', 'ESP32-S3 연결 끊기'),
                bool('isConnected', 'ESP32-S3 연결됨?'),
                '---',
                {
                    opcode: 'whenStart',
                    blockType: BlockType.HAT,
                    text: 'ESP32-S3 시작 시 (업로드 모드)',
                    isEdgeActivated: true,
                    restartExistingThreads: true
                },
                cmd('serialWrite', '[PORT] 에 [MODE] 방식으로 [TEXT] [NEWLINE] 쓰기', {
                    PORT: menuArg('serialPorts', 'serial0'),
                    MODE: menuArg('writeModes', '문자열'),
                    TEXT: strArg('hello'),
                    NEWLINE: menuArg('newlineModes', '줄바꿈')
                }),
                bool('serialAvailable', '[PORT] 읽을 수 있나요?', {
                    PORT: menuArg('serialPorts', 'serial0')
                }),
                rep('serialRead', '[PORT] 데이터 읽기', {
                    PORT: menuArg('serialPorts', 'serial0')
                }),
                rep('serialReadInt', '[PORT] 에서 int 읽기', {
                    PORT: menuArg('serialPorts', 'serial0')
                }),
                rep('toFixed', '[NUM] 소수점 [DIGITS] 자리 유지', {
                    NUM: numArg(123.123),
                    DIGITS: numArg(0)
                }),
                cmd('serial0Baud', 'serial0 보드레이트 [BAUD] 설정', {
                    BAUD: menuArg('bauds', '9600')
                }),
                cmd('serial1Setup', 'serial1 Rx [RX] Tx [TX] 보드레이트 [BAUD] 설정', {
                    RX: pinArg(0),
                    TX: pinArg(1),
                    BAUD: menuArg('bauds', '9600')
                }),
                '---',
                cmd('pinMode', '[PIN] 모드를 [MODE] 로 설정', {
                    PIN: pinArg(0),
                    MODE: menuArg('pinModes', 'OUTPUT')
                }),
                bool('digitalRead', '디지털 [PIN] 읽기', {PIN: pinArg(0)}),
                rep('analogRead', '아날로그 [PIN] 읽기', {PIN: pinArg(0)}),
                cmd('digitalWrite', '디지털 [PIN] 출력 [LEVEL]', {
                    PIN: pinArg(0),
                    LEVEL: menuArg('levels', 'LOW')
                }),
                cmd('pwmWrite', '아날로그 [PIN] PWM 출력 [VALUE]', {
                    PIN: pinArg(0),
                    VALUE: numArg(512)
                }),
                '---',
                rep('millis', '시스템 실행 시간(ms)'),
                rep('macAddress', 'MAC 주소'),
                '---',
                cmd('screenInit', '화면 방향 [DIR] 초기화', {
                    DIR: menuArg('screenDirs', '0')
                }),
                cmd('cameraShow', '[STATE] 카메라 화면 표시', {
                    STATE: menuArg('onOff', '켜기')
                }),
                cmd('screenBg', '배경색 [COLOR] 설정', {COLOR: colorArg('#ffffff')}),
                cmd('screenFlush', '캐시 내용 표시'),
                cmd('screenClear', '화면 지우기'),
                cmd('screenLocalImage', '로컬 이미지 X [X] Y [Y] 에 캐시 표시', {
                    X: numArg(0),
                    Y: numArg(0)
                }),
                cmd('screenTfImage', 'TF 카드 이미지 [FILE] 를 X [X] Y [Y] 에 캐시 표시', {
                    FILE: strArg('image.png'),
                    X: numArg(0),
                    Y: numArg(0)
                }),
                cmd('cameraSave', '사진을 TF 카드 [FILE] 에 저장', {
                    FILE: strArg('photo.bmp')
                }),
                cmd('screenTextLine', '텍스트 [TEXT] 를 [LINE] 줄에 색상 [COLOR] 으로 캐시 표시', {
                    TEXT: strArg('SEJONGLAB'),
                    LINE: menuArg('textLines', '1'),
                    COLOR: colorArg('#0000ff')
                }),
                cmd('screenClearLine', '[LINE] 줄의 텍스트 지우기', {
                    LINE: menuArg('textLines', '1')
                }),
                cmd('screenText', '텍스트 [TEXT] 를 X [X] Y [Y] 에 글꼴 [FONT] 색상 [COLOR] ' +
                    '줄바꿈 [WRAP] 자동 지우기 [AUTO] 로 캐시 표시', {
                    TEXT: strArg('SEJONGLAB'),
                    X: numArg(0),
                    Y: numArg(0),
                    FONT: menuArg('fonts', '24*24'),
                    COLOR: colorArg('#0000ff'),
                    WRAP: numArg(50),
                    AUTO: menuArg('yesNo', '예')
                }),
                cmd('screenPoint', 'X [X] Y [Y] 에 색상 [COLOR] 점을 캐시 그리기', {
                    X: numArg(0),
                    Y: numArg(0),
                    COLOR: colorArg('#0000ff')
                }),
                cmd('screenLineWidth', '선 너비 [WIDTH] 설정', {WIDTH: numArg(1)}),
                cmd('screenLine', 'X1 [X1] Y1 [Y1] 에서 X2 [X2] Y2 [Y2] 까지 색상 [COLOR] 선 캐시 그리기', {
                    X1: numArg(0),
                    Y1: numArg(0),
                    X2: numArg(240),
                    Y2: numArg(320),
                    COLOR: colorArg('#0000ff')
                }),
                cmd('screenCircle', 'X [X] Y [Y] 반지름 [R] 원 [FILL] 을 캐시 그리기 ' +
                    '테두리 [EDGE] 채우기 [FILL_COLOR]', {
                    X: numArg(120),
                    Y: numArg(160),
                    R: numArg(80),
                    FILL: menuArg('fillModes', '채우기'),
                    EDGE: colorArg('#0000ff'),
                    FILL_COLOR: colorArg('#0000ff')
                }),
                cmd('screenRect', 'X [X] Y [Y] 너비 [W] 높이 [H] 사각형 [FILL] 을 캐시 그리기 ' +
                    '테두리 [EDGE] 채우기 [FILL_COLOR]', {
                    X: numArg(40),
                    Y: numArg(40),
                    W: numArg(80),
                    H: numArg(120),
                    FILL: menuArg('fillModes', '채우기'),
                    EDGE: colorArg('#ff0000'),
                    FILL_COLOR: colorArg('#0000ff')
                }),
                cmd('screenQr', 'QR 코드 [TEXT] 표시', {
                    TEXT: strArg('https://sejonglab.example')
                }),
                cmd('screenQrClear', 'QR 코드 지우기'),
                '---',
                {
                    opcode: 'whenButton',
                    blockType: BlockType.HAT,
                    text: '버튼 [BTN] 이 [STATE] 일 때',
                    isEdgeActivated: true,
                    restartExistingThreads: true,
                    arguments: {
                        BTN: menuArg('buttons', 'A'),
                        STATE: menuArg('buttonStates', '눌림')
                    }
                },
                bool('buttonPressed', '버튼 [BTN] 이 [STATE] ?', {
                    BTN: menuArg('buttons', 'A'),
                    STATE: menuArg('buttonStates', '눌림')
                }),
                bool('gesture', '[POSE] 자세인가?', {
                    POSE: menuArg('poses', '앞으로 기울임')
                }),
                rep('temperature', '온도 [UNIT] 읽기', {
                    UNIT: menuArg('tempUnits', '°C')
                }),
                rep('ambientLight', '주변광 읽기'),
                rep('acceleration', '가속도 (mg) [AXIS] 읽기', {
                    AXIS: menuArg('axes', 'X')
                }),
                rep('soundLevel', '소리 레벨 읽기'),
                '---',
                cmd('ledOn', 'LED [INDEX] 색상 [COLOR] 켜기', {
                    INDEX: menuArg('ledIndexes', '0'),
                    COLOR: colorArg('#0000ff')
                }),
                cmd('ledOff', 'LED [INDEX] 끄기', {
                    INDEX: menuArg('ledIndexes', '전체')
                }),
                rep('ledRgb', '빨강 [R] 초록 [G] 파랑 [B]', {
                    R: numArg(255),
                    G: numArg(255),
                    B: numArg(255)
                }),
                cmd('ledBrightness', 'LED 밝기 [LEVEL] 설정', {
                    LEVEL: menuArg('brightness', '9')
                }),
                rep('ledBrightnessRead', 'LED 밝기 읽기'),
                '---',
                cmd('musicPlay', '내장 음악 [SONG] 을 백그라운드 재생', {
                    SONG: menuArg('songs', 'DADADADUM')
                }),
                cmd('musicStop', '백그라운드 재생 중지'),
                cmd('notePlay', '음표 [NOTE] 를 [BEATS] 박자 재생', {
                    NOTE: menuArg('notes', '낮은 C/C3'),
                    BEATS: menuArg('beats', '1')
                }),
                cmd('tfAudioPlay', 'TF 카드 오디오 [FILE] 를 백그라운드 재생', {
                    FILE: strArg('music.wav')
                }),
                cmd('tfAudioStop', 'TF 카드 오디오 중지'),
                cmd('audioRecord', '오디오를 [SECONDS] 동안 녹음하여 TF 카드 [FILE] 에 저장', {
                    SECONDS: numArg(10),
                    FILE: strArg('sound.wav')
                }),
                '---',
                cmd('aiMode', '[MODE] 모드로 전환', {
                    MODE: menuArg('aiModes', '얼굴 감지')
                }),
                bool('aiDetected', '[TARGET] 감지됨?', {
                    TARGET: menuArg('aiTargets', '얼굴')
                }),
                rep('faceAttr', '얼굴 속성 [ATTR] 가져오기', {
                    ATTR: menuArg('faceAttrs', '길이')
                }),
                cmd('faceLearn', '얼굴 학습'),
                cmd('faceRecognize', '얼굴 인식'),
                bool('faceDone', '인식 완료?'),
                rep('faceId', '인식된 얼굴 ID'),
                cmd('faceDelete', '얼굴 ID [ID] 삭제', {ID: numArg(1)}),
                cmd('faceDeleteAll', '모든 얼굴 ID 삭제'),
                rep('petFaceAttr', '고양이/강아지 얼굴 속성 [ATTR] 가져오기', {
                    ATTR: menuArg('faceAttrs', '길이')
                }),
                rep('qrRead', 'QR 코드 내용 읽기'),
                cmd('motionSensitivity', '동작 감지 민감도 [LEVEL] 설정', {
                    LEVEL: numArg(50)
                }),
                cmd('speechSetup', '음성 인식 [MODE] 깨우기 시간 [MS] ms 언어 [LANG] 설정', {
                    MODE: menuArg('speechModes', '연속'),
                    MS: numArg(6000),
                    LANG: menuArg('speechLangs', '중국어')
                }),
                cmd('speechCommandAdd', '음성 명령 ID [ID] [PHRASE] 추가', {
                    ID: numArg(0),
                    PHRASE: strArg('kai deng')
                }),
                bool('speechCommandDetected', '명령 ID [ID] 감지됨?', {ID: numArg(0)}),
                bool('speechAwake', '음성 인식이 깨어 있나요?'),
                cmd('ttsSpeed', '음성 합성 속도 [SPEED] 설정', {SPEED: numArg(2)}),
                cmd('ttsSpeak', '음성 합성 [TEXT]', {TEXT: strArg('안녕')})
            ],
            menus: {
                pins: {acceptReporters: false, items: pinItems()},
                serialPorts: {
                    acceptReporters: false,
                    items: ['serial0', 'serial1'].map(v => ({text: v, value: v}))
                },
                writeModes: {
                    acceptReporters: false,
                    items: ['문자열', '숫자'].map(v => ({text: v, value: v}))
                },
                newlineModes: {
                    acceptReporters: false,
                    items: ['줄바꿈', '줄바꿈 없음'].map(v => ({text: v, value: v}))
                },
                bauds: {
                    acceptReporters: false,
                    items: ['9600', '19200', '38400', '57600', '115200'].map(v => ({text: v, value: v}))
                },
                pinModes: {
                    acceptReporters: false,
                    items: ['OUTPUT', 'INPUT', 'INPUT_PULLUP', 'INPUT_PULLDOWN']
                        .map(v => ({text: v, value: v}))
                },
                levels: {
                    acceptReporters: false,
                    items: ['HIGH', 'LOW'].map(v => ({text: v, value: v}))
                },
                screenDirs: {
                    acceptReporters: false,
                    items: ['0', '1', '2', '3'].map(v => ({text: v, value: v}))
                },
                onOff: {
                    acceptReporters: false,
                    items: ['켜기', '끄기'].map(v => ({text: v, value: v}))
                },
                textLines: {
                    acceptReporters: false,
                    items: ['1', '2', '3', '4', '5', '6', '7', '8'].map(v => ({text: v, value: v}))
                },
                fonts: {
                    acceptReporters: false,
                    items: ['12*12', '16*16', '24*24', '32*32'].map(v => ({text: v, value: v}))
                },
                yesNo: {
                    acceptReporters: false,
                    items: ['예', '아니오'].map(v => ({text: v, value: v}))
                },
                fillModes: {
                    acceptReporters: false,
                    items: ['채우기', '채우지 않기'].map(v => ({text: v, value: v}))
                },
                buttons: {
                    acceptReporters: false,
                    items: ['A', 'B'].map(v => ({text: v, value: v}))
                },
                buttonStates: {
                    acceptReporters: false,
                    items: ['눌림', '놓음'].map(v => ({text: v, value: v}))
                },
                poses: {
                    acceptReporters: false,
                    items: ['앞으로 기울임', '뒤로 기울임', '왼쪽 기울임', '오른쪽 기울임', '흔들림', '자유낙하']
                        .map(v => ({text: v, value: v}))
                },
                tempUnits: {
                    acceptReporters: false,
                    items: ['°C', '°F'].map(v => ({text: v, value: v}))
                },
                axes: {
                    acceptReporters: false,
                    items: ['X', 'Y', 'Z'].map(v => ({text: v, value: v}))
                },
                ledIndexes: {
                    acceptReporters: false,
                    items: ['0', '1', '2', '전체'].map(v => ({text: v, value: v}))
                },
                brightness: {
                    acceptReporters: false,
                    items: ['0', '1', '2', '3', '4', '5', '6', '7', '8', '9'].map(v => ({text: v, value: v}))
                },
                songs: {
                    acceptReporters: false,
                    items: ['DADADADUM', 'ENTERTAINER', 'PRELUDE', 'ODE', 'NYAN', 'RINGTONE', 'FUNK',
                        'BLUES', 'BIRTHDAY', 'WEDDING', 'FUNERAL', 'PUNCHLINE', 'PYTHON', 'BADDY', 'CHASE',
                        'BA_DING', 'WAWAWAWAA', 'JUMP_UP', 'JUMP_DOWN', 'POWER_UP', 'POWER_DOWN']
                        .map(v => ({text: v, value: v}))
                },
                notes: {
                    acceptReporters: false,
                    items: ['낮은 C/C3', '낮은 C#/C#3', '낮은 D/D3', '낮은 D#/D#3', '낮은 E/E3', '낮은 F/F3',
                        '낮은 F#/F#3', '낮은 G/G3', '낮은 G#/G#3', '낮은 A/A3', '낮은 A#/A#3', '낮은 B/B3',
                        '가운데 C/C4', '가운데 D/D4', '가운데 E/E4', '가운데 F/F4', '가운데 G/G4',
                        '가운데 A/A4', '가운데 B/B4', '높은 C/C5'].map(v => ({text: v, value: v}))
                },
                beats: {
                    acceptReporters: false,
                    items: ['1', '2', '4', '1/2', '1/4', '1/8', '1/16'].map(v => ({text: v, value: v}))
                },
                aiModes: {
                    acceptReporters: false,
                    items: ['얼굴 감지', '얼굴 인식', '고양이/강아지 얼굴 감지', 'QR 코드', '동작 감지', '색상 감지']
                        .map(v => ({text: v, value: v}))
                },
                aiTargets: {
                    acceptReporters: false,
                    items: ['얼굴', '고양이/강아지 얼굴', 'QR 코드', '동작'].map(v => ({text: v, value: v}))
                },
                faceAttrs: {
                    acceptReporters: false,
                    items: ['길이', '너비', '높이', 'X', 'Y'].map(v => ({text: v, value: v}))
                },
                speechModes: {
                    acceptReporters: false,
                    items: ['연속', '한 번'].map(v => ({text: v, value: v}))
                },
                speechLangs: {
                    acceptReporters: false,
                    items: ['중국어', '영어', '한국어'].map(v => ({text: v, value: v}))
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

    serialWrite (args) {
        const newline = Cast.toString(args.NEWLINE) === '줄바꿈' ? 1 : 0;
        const text = Cast.toString(args.TEXT).replace(/[\r\n]/g, ' ');
        return this.bus.send(
            `ESP32_SERIAL_WRITE:${Cast.toString(args.PORT)}:${Cast.toString(args.MODE)}:${newline}:${text}`);
    }

    async serialAvailable (args) {
        const port = Cast.toString(args.PORT);
        const value = await this.bus.request(
            `ESP32_SERIAL_AVAIL_${port}`, `ESP32_SERIAL_AVAIL:${port}`);
        return value > 0;
    }

    serialRead (args) {
        const port = Cast.toString(args.PORT);
        return this.bus.requestText(`ESP32_SERIAL_DATA_${port}`, `ESP32_SERIAL_READ:${port}`);
    }

    serialReadInt (args) {
        const port = Cast.toString(args.PORT);
        return this.bus.request(`ESP32_SERIAL_INT_${port}`, `ESP32_SERIAL_READ_INT:${port}`);
    }

    toFixed (args) {
        return Cast.toNumber(args.NUM).toFixed(clamp(args.DIGITS, 0, 10));
    }

    serial0Baud (args) {
        return this.bus.send(`ESP32_SERIAL0_BAUD:${clamp(args.BAUD, 1200, 115200)}`);
    }

    serial1Setup (args) {
        return this.bus.send(
            `ESP32_SERIAL1:${clamp(args.RX, 0, 21)}:${clamp(args.TX, 0, 21)}:` +
            `${clamp(args.BAUD, 1200, 115200)}`);
    }

    pinMode (args) {
        return this.bus.send(`ESP32_PIN_MODE:${clamp(args.PIN, 0, 21)}:${Cast.toString(args.MODE)}`);
    }

    async digitalRead (args) {
        const pin = clamp(args.PIN, 0, 21);
        const value = await this.bus.request(`ESP32_DREAD_${pin}`, `ESP32_DREAD:${pin}`);
        return value > 0;
    }

    analogRead (args) {
        const pin = clamp(args.PIN, 0, 21);
        return this.bus.request(`ESP32_AREAD_${pin}`, `ESP32_AREAD:${pin}`);
    }

    digitalWrite (args) {
        const level = Cast.toString(args.LEVEL) === 'HIGH' ? 1 : 0;
        return this.bus.send(`ESP32_DWRITE:${clamp(args.PIN, 0, 21)}:${level}`);
    }

    pwmWrite (args) {
        return this.bus.send(`ESP32_PWM:${clamp(args.PIN, 0, 21)}:${clamp(args.VALUE, 0, 1023)}`);
    }

    millis () {
        return this.bus.request('ESP32_MILLIS', 'ESP32_MILLIS');
    }

    macAddress () {
        return this.bus.requestText('ESP32_MAC', 'ESP32_MAC');
    }

    screenInit (args) {
        return this.bus.send(`ESP32_SCREEN_INIT:${clamp(args.DIR, 0, 3)}`);
    }

    cameraShow (args) {
        return this.bus.send(`ESP32_CAMERA_SHOW:${Cast.toString(args.STATE) === '켜기' ? 1 : 0}`);
    }

    screenBg (args) {
        return this.bus.send(`ESP32_SCREEN_BG:${color(args.COLOR)}`);
    }

    screenFlush () {
        return this.bus.send('ESP32_SCREEN_FLUSH');
    }

    screenClear () {
        return this.bus.send('ESP32_SCREEN_CLEAR');
    }

    screenLocalImage (args) {
        return this.bus.send(`ESP32_SCREEN_LOCAL_IMAGE:${clamp(args.X, 0, 1000)}:${clamp(args.Y, 0, 1000)}`);
    }

    screenTfImage (args) {
        return this.bus.send(
            `ESP32_SCREEN_TF_IMAGE:${clean(args.FILE)}:${clamp(args.X, 0, 1000)}:${clamp(args.Y, 0, 1000)}`);
    }

    cameraSave (args) {
        return this.bus.send(`ESP32_CAMERA_SAVE:${clean(args.FILE)}`);
    }

    screenTextLine (args) {
        return this.bus.send(
            `ESP32_SCREEN_TEXT_LINE:${clamp(args.LINE, 1, 8)}:${color(args.COLOR)}:${clean(args.TEXT)}`);
    }

    screenClearLine (args) {
        return this.bus.send(`ESP32_SCREEN_CLEAR_LINE:${clamp(args.LINE, 1, 8)}`);
    }

    screenText (args) {
        return this.bus.send(
            `ESP32_SCREEN_TEXT:${clamp(args.X, 0, 1000)}:${clamp(args.Y, 0, 1000)}:` +
            `${Cast.toString(args.FONT)}:${color(args.COLOR)}:${clamp(args.WRAP, 0, 1000)}:` +
            `${Cast.toString(args.AUTO) === '예' ? 1 : 0}:${clean(args.TEXT)}`);
    }

    screenPoint (args) {
        return this.bus.send(
            `ESP32_SCREEN_POINT:${clamp(args.X, 0, 1000)}:${clamp(args.Y, 0, 1000)}:${color(args.COLOR)}`);
    }

    screenLineWidth (args) {
        return this.bus.send(`ESP32_SCREEN_LINE_WIDTH:${clamp(args.WIDTH, 1, 20)}`);
    }

    screenLine (args) {
        return this.bus.send(
            `ESP32_SCREEN_LINE:${clamp(args.X1, 0, 1000)}:${clamp(args.Y1, 0, 1000)}:` +
            `${clamp(args.X2, 0, 1000)}:${clamp(args.Y2, 0, 1000)}:${color(args.COLOR)}`);
    }

    screenCircle (args) {
        return this.bus.send(
            `ESP32_SCREEN_CIRCLE:${clamp(args.X, 0, 1000)}:${clamp(args.Y, 0, 1000)}:` +
            `${clamp(args.R, 0, 1000)}:${Cast.toString(args.FILL) === '채우기' ? 1 : 0}:` +
            `${color(args.EDGE)}:${color(args.FILL_COLOR)}`);
    }

    screenRect (args) {
        return this.bus.send(
            `ESP32_SCREEN_RECT:${clamp(args.X, 0, 1000)}:${clamp(args.Y, 0, 1000)}:` +
            `${clamp(args.W, 0, 1000)}:${clamp(args.H, 0, 1000)}:` +
            `${Cast.toString(args.FILL) === '채우기' ? 1 : 0}:${color(args.EDGE)}:${color(args.FILL_COLOR)}`);
    }

    screenQr (args) {
        return this.bus.send(`ESP32_SCREEN_QR:${clean(args.TEXT)}`);
    }

    screenQrClear () {
        return this.bus.send('ESP32_SCREEN_QR_CLEAR');
    }

    whenButton (args, util) {
        const btn = Cast.toString(args.BTN);
        const want = Cast.toString(args.STATE) === '눌림' ? '1' : '0';
        const event = this.bus.events[`BUTTON_${btn}`];
        if (!event) return false;
        // Consume each event per hat block, not per button: the press and
        // release hats share one event stream, so a shared counter lets
        // whichever hat is polled first swallow the other's transition.
        const hatKey = util && util.thread && util.thread.topBlock ?
            `${util.target.id}:${util.thread.topBlock}` : `${btn}:${want}`;
        // Count transitions to the wanted value: a press and release
        // arriving between two polls must not collapse into one value.
        const valueSeq = event.valueSeqs ? (event.valueSeqs[want] || 0) : event.seq;
        if (this._lastButtonSeq[hatKey] === valueSeq) return false;
        this._lastButtonSeq[hatKey] = valueSeq;
        return valueSeq > 0;
    }

    async buttonPressed (args) {
        const btn = Cast.toString(args.BTN);
        const value = await this.bus.request(`ESP32_BUTTON_${btn}`, `ESP32_BUTTON:${btn}`);
        return Cast.toString(args.STATE) === '눌림' ? value > 0 : value <= 0;
    }

    async gesture (args) {
        const pose = Cast.toString(args.POSE);
        const value = await this.bus.request(`ESP32_GESTURE_${pose}`, `ESP32_GESTURE:${pose}`, 1000);
        return value > 0;
    }

    temperature (args) {
        const unit = Cast.toString(args.UNIT) === '°F' ? 'F' : 'C';
        return this.bus.request(`ESP32_TEMP_${unit}`, `ESP32_TEMP:${unit}`, 1000);
    }

    ambientLight () {
        return this.bus.request('ESP32_LIGHT', 'ESP32_LIGHT', 1000);
    }

    acceleration (args) {
        const axis = Cast.toString(args.AXIS);
        return this.bus.request(`ESP32_ACCEL_${axis}`, `ESP32_ACCEL:${axis}`, 1000);
    }

    soundLevel () {
        return this.bus.request('ESP32_SOUND_LEVEL', 'ESP32_SOUND_LEVEL', 2000);
    }

    ledOn (args) {
        return this.bus.send(`ESP32_LED_ON:${Cast.toString(args.INDEX)}:${color(args.COLOR)}`);
    }

    ledOff (args) {
        return this.bus.send(`ESP32_LED_OFF:${Cast.toString(args.INDEX)}`);
    }

    ledRgb (args) {
        const hex = value => clamp(value, 0, 255)
            .toString(16)
            .padStart(2, '0');
        const r = hex(args.R);
        const g = hex(args.G);
        const b = hex(args.B);
        return `#${r}${g}${b}`;
    }

    ledBrightness (args) {
        return this.bus.send(`ESP32_LED_BRIGHT:${clamp(args.LEVEL, 0, 9)}`);
    }

    ledBrightnessRead () {
        return this.bus.request('ESP32_LED_BRIGHT', 'ESP32_LED_BRIGHT_READ');
    }

    musicPlay (args) {
        return this.bus.send(`ESP32_MUSIC:${clean(args.SONG)}`);
    }

    musicStop () {
        return this.bus.send('ESP32_MUSIC_STOP');
    }

    notePlay (args) {
        return this.bus.send(`ESP32_NOTE:${clean(args.NOTE)}:${Cast.toString(args.BEATS)}`);
    }

    tfAudioPlay (args) {
        return this.bus.send(`ESP32_TF_AUDIO:${clean(args.FILE)}`);
    }

    tfAudioStop () {
        return this.bus.send('ESP32_TF_AUDIO_STOP');
    }

    audioRecord (args) {
        return this.bus.send(`ESP32_AUDIO_RECORD:${clamp(args.SECONDS, 1, 600)}:${clean(args.FILE)}`);
    }

    aiMode (args) {
        return this.bus.send(`ESP32_AI_MODE:${clean(args.MODE)}`);
    }

    async aiDetected (args) {
        const target = Cast.toString(args.TARGET);
        const value = await this.bus.request(`ESP32_AI_DETECTED_${target}`, `ESP32_AI_DETECTED:${target}`, 1000);
        return value > 0;
    }

    faceAttr (args) {
        const attr = Cast.toString(args.ATTR);
        return this.bus.request(`ESP32_FACE_ATTR_${attr}`, `ESP32_FACE_ATTR:${attr}`, 1000);
    }

    faceLearn () {
        return this.bus.send('ESP32_FACE_LEARN');
    }

    faceRecognize () {
        return this.bus.send('ESP32_FACE_RECOGNIZE');
    }

    async faceDone () {
        const value = await this.bus.request('ESP32_FACE_DONE', 'ESP32_FACE_DONE', 1000);
        return value > 0;
    }

    faceId () {
        return this.bus.request('ESP32_FACE_ID', 'ESP32_FACE_ID', 1000);
    }

    faceDelete (args) {
        return this.bus.send(`ESP32_FACE_DELETE:${clamp(args.ID, 0, 255)}`);
    }

    faceDeleteAll () {
        return this.bus.send('ESP32_FACE_DELETE_ALL');
    }

    petFaceAttr (args) {
        const attr = Cast.toString(args.ATTR);
        return this.bus.request(`ESP32_PET_ATTR_${attr}`, `ESP32_PET_ATTR:${attr}`, 1000);
    }

    qrRead () {
        return this.bus.requestText('ESP32_QR', 'ESP32_QR_READ', 1500);
    }

    motionSensitivity (args) {
        return this.bus.send(`ESP32_MOTION_SENS:${clamp(args.LEVEL, 0, 100)}`);
    }

    speechSetup (args) {
        return this.bus.send(
            `ESP32_SPEECH_SETUP:${clean(args.MODE)}:${clamp(args.MS, 0, 60000)}:${clean(args.LANG)}`);
    }

    speechCommandAdd (args) {
        return this.bus.send(`ESP32_SPEECH_CMD:${clamp(args.ID, 0, 255)}:${clean(args.PHRASE)}`);
    }

    async speechCommandDetected (args) {
        const id = clamp(args.ID, 0, 255);
        const value = await this.bus.request(`ESP32_SPEECH_DETECTED_${id}`, `ESP32_SPEECH_DETECTED:${id}`, 1000);
        return value > 0;
    }

    async speechAwake () {
        const value = await this.bus.request('ESP32_SPEECH_AWAKE', 'ESP32_SPEECH_AWAKE', 1000);
        return value > 0;
    }

    ttsSpeed (args) {
        return this.bus.send(`ESP32_TTS_SPEED:${clamp(args.SPEED, 0, 10)}`);
    }

    ttsSpeak (args) {
        return this.bus.send(`ESP32_TTS:${clean(args.TEXT)}`);
    }
}

module.exports = SejongLabEsp32S3Blocks;
