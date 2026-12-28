const ArgumentType = require('../../extension-support/argument-type');
const BlockType = require('../../extension-support/block-type');
const Cast = require('../../util/cast');
const formatMessage = require('format-message');
const {getSerialBus} = require('../sejonglab_arduino/serial-bus');

/**
 * SejongLab HuskyLens AI camera extension.
 *
 * Blocks follow the Mind+ HuskyLens block set, all labels in Korean.
 * The HuskyLens module is wired to an Arduino Uno or ESP32-S3 board
 * (I2C or UART); blocks send HL_ prefixed text commands over the shared
 * Web Serial bus and the board firmware talks to the camera.
 * Numeric replies use SENSOR:<key>:<value>.
 */
const clamp = (value, min, max) => Math.max(min, Math.min(max, Math.round(Cast.toNumber(value))));
const clean = value => Cast.toString(value).replace(/[\r\n:]/g, ' ');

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
const hat = (opcode, text) => ({
    opcode,
    blockType: BlockType.HAT,
    text,
    isEdgeActivated: true,
    restartExistingThreads: true,
    arguments: {}
});
const numArg = defaultValue => ({type: ArgumentType.NUMBER, defaultValue});
const strArg = defaultValue => ({type: ArgumentType.STRING, defaultValue});
const menuArg = (menu, defaultValue) => ({type: ArgumentType.STRING, menu, defaultValue});
const typeArg = () => menuArg('resultTypes', 'frame');
const attrArg = () => menuArg('attrs', 'ID');
const idArg = () => numArg(1);

class SejongLabHuskyLensBlocks {
    constructor (runtime) {
        this.runtime = runtime;
        this.bus = getSerialBus();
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
            id: 'sejongHuskyLens',
            name: formatMessage({
                id: 'sejongHuskyLens.categoryName',
                default: '세종랩 허스키렌즈',
                description: 'Label for the SejongLab HuskyLens extension category'
            }),
            color1: '#F08C00',
            color2: '#E67700',
            color3: '#B85C00',
            subcategoryPrefix: '허스키렌즈',
            subcategories: ['기본', '결과', 'ID 결과', '개수', 'ID 개수', '학습', '화면', '저장'],
            blocks: [
                hat('whenStart', '허스키렌즈 시작 시 (업로드 모드)'),
                cmd('init', '허스키렌즈 [MODE] 초기화 성공할 때까지', {
                    MODE: menuArg('linkModes', 'I2C')
                }),
                cmd('switchAlgorithm', '허스키렌즈 알고리즘을 [ALGO]로 전환', {
                    ALGO: menuArg('algorithms', '0')
                }),
                cmd('requestData', '허스키렌즈 데이터 한 번 요청해 결과에 저장'),
                '---',
                rep('learnedCount', '허스키렌즈 학습된 ID 총 개수'),
                bool('isOnScreen', '허스키렌즈 [TYPE]이 화면에 있습니까?', {TYPE: typeArg()}),
                rep('closestAttr', '허스키렌즈 화면 중앙에 가장 가까운 [TYPE]의 [ATTR] 가져오기', {
                    TYPE: typeArg(),
                    ATTR: attrArg()
                }),
                '---',
                bool('idLearned', '허스키렌즈 ID [ID]이 학습됐습니까?', {ID: idArg()}),
                bool('idOnScreen', '허스키렌즈 ID [ID] [TYPE]이 화면에 있습니까?', {
                    ID: idArg(),
                    TYPE: typeArg()
                }),
                rep('idAttr', '허스키렌즈 ID [ID] [TYPE]의 [ATTR] 가져오기', {
                    ID: idArg(),
                    TYPE: typeArg(),
                    ATTR: attrArg()
                }),
                '---',
                rep('totalCount', '허스키렌즈 [TYPE] 총 개수', {TYPE: typeArg()}),
                rep('nthAttr', '허스키렌즈 [N]번째 [TYPE]의 [ATTR] 가져오기', {
                    N: numArg(1),
                    TYPE: typeArg(),
                    ATTR: attrArg()
                }),
                '---',
                rep('idTotalCount', '허스키렌즈 ID [ID] [TYPE] 총 개수', {
                    ID: idArg(),
                    TYPE: typeArg()
                }),
                rep('idNthAttr', '허스키렌즈 ID [ID]의 [N]번째 [TYPE] [ATTR] 가져오기', {
                    ID: idArg(),
                    N: numArg(1),
                    TYPE: typeArg(),
                    ATTR: attrArg()
                }),
                '---',
                cmd('learnOnce', '허스키렌즈 ID [ID] 한 번 자동 학습', {ID: idArg()}),
                cmd('forgetAll', '허스키렌즈 현재 알고리즘 학습 데이터 모두 지우기'),
                cmd('nameId', '허스키렌즈 현재 알고리즘 ID [ID] 이름을 [NAME]으로 지정', {
                    ID: idArg(),
                    NAME: strArg('세종랩')
                }),
                '---',
                cmd('showText', '허스키렌즈 화면 x [X] y [Y] 위치에 사용자 텍스트 [TEXT] 표시', {
                    X: numArg(230),
                    Y: numArg(35),
                    TEXT: strArg('세종랩')
                }),
                cmd('clearText', '허스키렌즈 화면 사용자 텍스트 모두 지우기'),
                '---',
                cmd('takePhoto', '허스키렌즈 [KIND] 찍어 SD 카드에 저장', {
                    KIND: menuArg('photoKinds', 'photo')
                }),
                cmd('modelSaveLoad', '허스키렌즈 현재 알고리즘 데이터를 SD 카드 [N]번 모델로 [MODE]', {
                    N: menuArg('modelNumbers', '0'),
                    MODE: menuArg('modelModes', 'save')
                })
            ],
            menus: {
                linkModes: {
                    acceptReporters: false,
                    items: [
                        {text: 'I2C 연결', value: 'I2C'},
                        {text: 'UART 연결', value: 'UART'}
                    ]
                },
                algorithms: {
                    acceptReporters: false,
                    items: [
                        {text: '얼굴 인식', value: '0'},
                        {text: '물체 추적', value: '1'},
                        {text: '물체 인식', value: '2'},
                        {text: '선 추적', value: '3'},
                        {text: '색상 인식', value: '4'},
                        {text: '태그 인식', value: '5'},
                        {text: '물체 분류', value: '6'}
                    ]
                },
                resultTypes: {
                    acceptReporters: false,
                    items: [
                        {text: '프레임', value: 'frame'},
                        {text: '화살표', value: 'arrow'}
                    ]
                },
                attrs: {
                    acceptReporters: false,
                    items: [
                        {text: 'ID', value: 'ID'},
                        {text: 'X 중심', value: 'X'},
                        {text: 'Y 중심', value: 'Y'},
                        {text: '너비', value: 'W'},
                        {text: '높이', value: 'H'}
                    ]
                },
                photoKinds: {
                    acceptReporters: false,
                    items: [
                        {text: '사진', value: 'photo'},
                        {text: '화면 캡처', value: 'screenshot'}
                    ]
                },
                modelNumbers: {
                    acceptReporters: false,
                    items: ['0', '1', '2', '3', '4'].map(v => ({text: v, value: v}))
                },
                modelModes: {
                    acceptReporters: false,
                    items: [
                        {text: '저장', value: 'save'},
                        {text: '불러오기', value: 'load'}
                    ]
                }
            }
        };
    }

    whenStart () {
        return this._started;
    }

    async init (args) {
        const mode = Cast.toString(args.MODE) === 'UART' ? 'UART' : 'I2C';
        // "성공할 때까지": retry the knock for a few seconds.
        for (let attempt = 0; attempt < 10; attempt++) {
            const value = await this.bus.request('HL_INIT', `HL_INIT:${mode}`, 600);
            if (value > 0) return;
            if (!this.bus.isConnected()) return;
        }
    }

    switchAlgorithm (args) {
        return this.bus.send(`HL_ALGORITHM:${clamp(args.ALGO, 0, 6)}`);
    }

    requestData () {
        return this.bus.request('HL_REQUEST', 'HL_REQUEST', 1500);
    }

    learnedCount () {
        return this.bus.request('HL_LEARNED_COUNT', 'HL_LEARNED_COUNT', 1500);
    }

    async isOnScreen (args) {
        const type = Cast.toString(args.TYPE);
        const value = await this.bus.request(`HL_ON_SCREEN_${type}`, `HL_ON_SCREEN:${type}`, 1500);
        return value > 0;
    }

    closestAttr (args) {
        const type = Cast.toString(args.TYPE);
        const attr = Cast.toString(args.ATTR);
        return this.bus.request(
            `HL_CLOSEST_${type}_${attr}`, `HL_CLOSEST:${type}:${attr}`, 1500);
    }

    async idLearned (args) {
        const id = clamp(args.ID, 0, 255);
        const value = await this.bus.request(`HL_ID_LEARNED_${id}`, `HL_ID_LEARNED:${id}`, 1500);
        return value > 0;
    }

    async idOnScreen (args) {
        const id = clamp(args.ID, 0, 255);
        const type = Cast.toString(args.TYPE);
        const value = await this.bus.request(
            `HL_ID_ON_SCREEN_${id}_${type}`, `HL_ID_ON_SCREEN:${id}:${type}`, 1500);
        return value > 0;
    }

    idAttr (args) {
        const id = clamp(args.ID, 0, 255);
        const type = Cast.toString(args.TYPE);
        const attr = Cast.toString(args.ATTR);
        return this.bus.request(
            `HL_ID_ATTR_${id}_${type}_${attr}`, `HL_ID_ATTR:${id}:${type}:${attr}`, 1500);
    }

    totalCount (args) {
        const type = Cast.toString(args.TYPE);
        return this.bus.request(`HL_TOTAL_${type}`, `HL_TOTAL:${type}`, 1500);
    }

    nthAttr (args) {
        const n = clamp(args.N, 1, 100);
        const type = Cast.toString(args.TYPE);
        const attr = Cast.toString(args.ATTR);
        return this.bus.request(
            `HL_NTH_${n}_${type}_${attr}`, `HL_NTH:${n}:${type}:${attr}`, 1500);
    }

    idTotalCount (args) {
        const id = clamp(args.ID, 0, 255);
        const type = Cast.toString(args.TYPE);
        return this.bus.request(
            `HL_ID_TOTAL_${id}_${type}`, `HL_ID_TOTAL:${id}:${type}`, 1500);
    }

    idNthAttr (args) {
        const id = clamp(args.ID, 0, 255);
        const n = clamp(args.N, 1, 100);
        const type = Cast.toString(args.TYPE);
        const attr = Cast.toString(args.ATTR);
        return this.bus.request(
            `HL_ID_NTH_${id}_${n}_${type}_${attr}`, `HL_ID_NTH:${id}:${n}:${type}:${attr}`, 1500);
    }

    learnOnce (args) {
        return this.bus.send(`HL_LEARN:${clamp(args.ID, 1, 255)}`);
    }

    forgetAll () {
        return this.bus.send('HL_FORGET');
    }

    nameId (args) {
        return this.bus.send(`HL_NAME:${clamp(args.ID, 1, 255)}:${clean(args.NAME)}`);
    }

    showText (args) {
        return this.bus.send(
            `HL_TEXT:${clamp(args.X, 0, 320)}:${clamp(args.Y, 0, 240)}:${clean(args.TEXT)}`);
    }

    clearText () {
        return this.bus.send('HL_TEXT_CLEAR');
    }

    takePhoto (args) {
        return this.bus.send(`HL_PHOTO:${Cast.toString(args.KIND) === 'screenshot' ? 'screenshot' : 'photo'}`);
    }

    modelSaveLoad (args) {
        const mode = Cast.toString(args.MODE) === 'load' ? 'load' : 'save';
        return this.bus.send(`HL_MODEL:${mode}:${clamp(args.N, 0, 4)}`);
    }
}

module.exports = SejongLabHuskyLensBlocks;
