/**
 * Convert blocks to a SejongLab stored program for download mode.
 *
 * The program is a list of text instructions the board firmware stores in
 * non-volatile memory (EEPROM / Preferences) and runs on power-up:
 *   CMD:<device command>   run one realtime-protocol command
 *   WAIT:<ms>
 *   REPEAT:<n> ... END, FOREVER ... END, BREAK
 *   IF:<sensor expr>:<op>:<value> ... [ELSE ...] END
 *   UNTIL:<sensor expr>:<op>:<value>   wait until the condition holds
 * Sensor expressions are read by the firmware interpreter, e.g.
 * AREAD:0, BUTTON:4, ULTRA, ESP32_AREAD:4, ESP32_BUTTON:A, HL_TOTAL:frame.
 * Unsupported blocks are collected and reported to the student.
 */

const inputValue = (blocks, block, name, fallback) => {
    const input = block.inputs && block.inputs[name];
    if (!input) return fallback;
    const childId = input.block || input.shadow;
    const child = childId && blocks[childId];
    if (!child) return fallback;
    const fields = child.fields || {};
    const firstField = Object.values(fields)[0];
    if (firstField && typeof firstField.value !== 'undefined') return firstField.value;
    return fallback;
};

const inputBlock = (blocks, block, name) => {
    const input = block.inputs && block.inputs[name];
    if (!input) return null;
    const childId = input.block || input.shadow;
    return (childId && blocks[childId]) || null;
};

const num = (blocks, block, name, fallback) => {
    const value = Number(inputValue(blocks, block, name, fallback));
    return Number.isNaN(value) ? fallback : value;
};

const str = (blocks, block, name, fallback) =>
    String(inputValue(blocks, block, name, fallback)).replace(/[\r\n]/g, ' ');

const menu = (blocks, block, name, fallback) =>
    String(inputValue(blocks, block, name, fallback));

const clamp = (value, min, max) => Math.max(min, Math.min(max, Math.round(value)));

/** Map a reporter/boolean block to a firmware sensor expression. */
const sensorExpr = (blocks, block) => {
    if (!block) return null;
    const op = block.opcode;
    switch (op) {
    case 'sejongArduino_analogRead':
        return `AREAD:${clamp(num(blocks, block, 'PIN', 0), 0, 5)}`;
    case 'sejongArduino_soilRead':
        return `AREAD:${clamp(Number(menu(blocks, block, 'PIN', '1')), 0, 5)}`;
    case 'sejongArduino_lightRead':
        return `AREAD:${clamp(Number(menu(blocks, block, 'PIN', '0')), 0, 5)}`;
    case 'sejongArduino_buttonRead':
        return `BUTTON:${clamp(Number(menu(blocks, block, 'PIN', '4')), 2, 13)}`;
    case 'sejongArduino_ultraDistance':
        return 'ULTRA';
    case 'sejongArduino_dhtTemp':
        return `DHT_TEMP:${clamp(Number(menu(blocks, block, 'PIN', '4')), 2, 13)}`;
    case 'sejongArduino_dhtHumi':
        return `DHT_HUMI:${clamp(Number(menu(blocks, block, 'PIN', '4')), 2, 13)}`;
    case 'sejongEsp32S3_analogRead':
        return `ESP32_AREAD:${clamp(Number(menu(blocks, block, 'PIN', '0')), 0, 21)}`;
    case 'sejongEsp32S3_digitalRead':
        return `ESP32_DREAD:${clamp(Number(menu(blocks, block, 'PIN', '0')), 0, 21)}`;
    case 'sejongEsp32S3_buttonPressed':
        return `ESP32_BUTTON:${menu(blocks, block, 'BTN', 'A')}`;
    case 'sejongEsp32S3_temperature':
        return 'ESP32_TEMP';
    case 'sejongEsp32S3_ambientLight':
        return 'ESP32_LIGHT';
    case 'sejongEsp32S3_acceleration':
        return `ESP32_ACCEL:${menu(blocks, block, 'AXIS', 'X')}`;
    case 'sejongEsp32S3_soundLevel':
        return 'ESP32_SOUND_LEVEL';
    case 'sejongEsp32S3_millis':
        return 'ESP32_MILLIS';
    case 'sejongEsp32S3_ledBrightnessRead':
        return 'ESP32_LED_BRIGHT';
    case 'sejongEsp32Basic_digitalRead':
        return `E32_DREAD:${clamp(Number(menu(blocks, block, 'PIN', '34')), 0, 39)}`;
    case 'sejongEsp32Basic_analogRead':
        return `E32_AREAD:${clamp(Number(menu(blocks, block, 'PIN', '34')), 0, 39)}`;
    case 'sejongEsp32Basic_cdsRead':
        return `E32_CDS:${clamp(Number(menu(blocks, block, 'PIN', '4')), 0, 39)}`;
    case 'sejongEsp32Basic_dhtTemp':
        return `E32_DHT_TEMP:${clamp(Number(menu(blocks, block, 'PIN', '27')), 0, 39)}`;
    case 'sejongEsp32Basic_dhtHumi':
        return `E32_DHT_HUMI:${clamp(Number(menu(blocks, block, 'PIN', '27')), 0, 39)}`;
    case 'sejongEsp32Basic_touchPressed':
        return `E32_TOUCH:${clamp(Number(menu(blocks, block, 'PIN', '33')), 0, 39)}`;
    case 'sejongEsp32Basic_colorRed':
        return 'E32_COLOR:R';
    case 'sejongEsp32Basic_colorGreen':
        return 'E32_COLOR:G';
    case 'sejongEsp32Basic_colorBlue':
        return 'E32_COLOR:B';
    case 'sejongHuskyLens_totalCount':
        return `HL_TOTAL:${menu(blocks, block, 'TYPE', 'frame')}`;
    case 'sejongHuskyLens_learnedCount':
        return 'HL_LEARNED_COUNT';
    case 'sejongHuskyLens_isOnScreen':
        return `HL_ON_SCREEN:${menu(blocks, block, 'TYPE', 'frame')}`;
    case 'sejongHuskyLens_idOnScreen':
        return `HL_ID_ON_SCREEN:${clamp(num(blocks, block, 'ID', 1), 0, 255)}:` +
            `${menu(blocks, block, 'TYPE', 'frame')}`;
    case 'sejongHuskyLens_idTotalCount':
        return `HL_ID_TOTAL:${clamp(num(blocks, block, 'ID', 1), 0, 255)}:` +
            `${menu(blocks, block, 'TYPE', 'frame')}`;
    case 'sejongWifi_wifiConnected':
        return 'NET_WIFI_CONNECTED';
    case 'sejongWifi_httpStatus':
        return 'NET_HTTP_STATUS';
    default:
        return null;
    }
};

const compareOps = {
    operator_gt: '>',
    operator_lt: '<',
    operator_equals: '=='
};

/** Convert a condition block to "<expr>:<op>:<value>", or null. */
const conditionExpr = (blocks, block) => {
    if (!block) return null;
    if (compareOps[block.opcode]) {
        const left = inputBlock(blocks, block, 'OPERAND1');
        const right = inputBlock(blocks, block, 'OPERAND2');
        const leftExpr = sensorExpr(blocks, left);
        const rightExpr = sensorExpr(blocks, right);
        if (leftExpr && !rightExpr) {
            return `${leftExpr}:${compareOps[block.opcode]}:${num(blocks, block, 'OPERAND2', 0)}`;
        }
        if (rightExpr && !leftExpr) {
            const flipped = {'>': '<', '<': '>', '==': '=='}[compareOps[block.opcode]];
            return `${rightExpr}:${flipped}:${num(blocks, block, 'OPERAND1', 0)}`;
        }
        return null;
    }
    const expr = sensorExpr(blocks, block);
    if (expr) return `${expr}:==:1`;
    return null;
};

/** Map a device command block to a realtime-protocol command string. */
const deviceCommand = (blocks, block) => {
    const op = block.opcode;
    const m = (name, fallback) => menu(blocks, block, name, fallback);
    const n = (name, fallback) => num(blocks, block, name, fallback);
    const s = (name, fallback) => str(blocks, block, name, fallback).replace(/:/g, ' ');
    // Wi-Fi/HTTP values keep ':' (URLs, headers); tabs are the NET_
    // protocol separator, so they cannot appear inside a value.
    const r = (name, fallback) => str(blocks, block, name, fallback).replace(/\t/g, ' ');
    switch (op) {
    // Arduino
    case 'sejongArduino_digitalWrite':
        return `DWRITE:${clamp(n('PIN', 6), 2, 13)}:${m('STATE', '1') === '0' ? 0 : 1}`;
    case 'sejongArduino_servoWrite':
        return `SERVO:${clamp(n('PIN', 8), 2, 13)}:${clamp(n('ANGLE', 90), 0, 180)}`;
    case 'sejongArduino_lcdInit': return `LCD_INIT:${m('ADDR', '0x27')}`;
    case 'sejongArduino_lcdCursor': return `LCD_CURSOR:${m('ROW', '0')}:${m('COL', '0')}`;
    case 'sejongArduino_lcdText': return `LCD_TEXT:${s('TEXT', 'sejonglab')}`;
    case 'sejongArduino_lcdNumber': return `LCD_NUM:${n('NUM', 0)}`;
    case 'sejongArduino_lcdClear': return 'LCD_CLEAR';
    case 'sejongArduino_ultraSetup': return `ULTRA_SETUP:${m('TRIG', '13')}:${m('ECHO', '12')}`;
    case 'sejongArduino_btSetup': return `BT_SETUP:${m('RX', '2')}:${m('TX', '3')}:${m('BAUD', '9600')}`;
    case 'sejongArduino_btName': return `BT_NAME:${s('NAME', 'SEJONGLAB')}`;
    case 'sejongArduino_btSend': return `BT_SEND:${n('VALUE', 0)}`;
    case 'sejongArduino_buzzer':
        return `BUZZER:${m('PIN', '5')}:${m('NOTE', '370')}:${n('BEATS', 1)}`;
    case 'sejongArduino_rgbLed':
        return `RGB:${clamp(n('R', 100), 0, 255)}:${clamp(n('G', 100), 0, 255)}:` +
            `${clamp(n('B', 100), 0, 255)}:${m('RPIN', '9')}:${m('GPIN', '10')}:${m('BPIN', '11')}`;
    case 'sejongArduino_led6On': return `DWRITE:${m('PIN', '6')}:1`;
    case 'sejongArduino_led6Off': return `DWRITE:${m('PIN', '6')}:0`;
    case 'sejongArduino_neoInit': return `NEO_INIT:${clamp(n('COUNT', 1), 1, 300)}:${m('PIN', '6')}`;
    case 'sejongArduino_neoSet':
        return `NEO_SET:${clamp(n('INDEX', 0), 0, 299)}:${clamp(n('R', 0), 0, 255)}:` +
            `${clamp(n('G', 0), 0, 255)}:${clamp(n('B', 0), 0, 255)}`;
    case 'sejongArduino_neoAll':
        return `NEO_ALL:${clamp(n('COUNT', 0), 0, 300)}:${clamp(n('R', 0), 0, 255)}:` +
            `${clamp(n('G', 0), 0, 255)}:${clamp(n('B', 0), 0, 255)}`;
    case 'sejongArduino_neoOff': return 'NEO_OFF';
    case 'sejongArduino_mp3Init': return `MP3_INIT:${m('RX', '10')}:${m('TX', '11')}`;
    case 'sejongArduino_mp3Volume': return `MP3_VOL:${clamp(n('VOL', 10), 0, 30)}`;
    case 'sejongArduino_mp3Play': return `MP3_PLAY:${clamp(n('TRACK', 1), 1, 999)}`;
    case 'sejongArduino_mp3Stop': return 'MP3_STOP';
    case 'sejongArduino_servoUse': return `SERVO_USE:${m('SERVO', '1')}:${m('PIN', '8')}`;
    case 'sejongArduino_servoMove':
        return `SERVO_N:${m('SERVO', '1')}:${clamp(n('ANGLE', 90), 0, 180)}`;
    case 'sejongArduino_motor1':
    case 'sejongArduino_motor2': {
        const motor = op.endsWith('1') ? 1 : 2;
        return `MOTOR:${motor}:${m('DIR', '1')}:${clamp(n('SPEED', 0), 0, 255)}:` +
            `${m('EN', motor === 1 ? '5' : '6')}:${m('IN1', motor === 1 ? '7' : '12')}:` +
            `${m('IN2', motor === 1 ? '8' : '13')}`;
    }
    case 'sejongArduino_matrixInit':
        return `MATRIX_INIT:${m('DIN', '6')}:${m('CS', '7')}:${m('CLK', '8')}`;
    case 'sejongArduino_matrixBright': return `MATRIX_BRIGHT:${clamp(n('LEVEL', 8), 0, 15)}`;
    case 'sejongArduino_matrixShow': {
        // Matrix field value is 64 chars; older projects stored comma rows.
        const raw = s('PATTERN', '').replace(/[^01,]/g, '');
        const rows = raw.includes(',') ? raw.split(',') :
            (raw.padEnd(64, '0').match(/.{8}/g) || []);
        const pattern = rows.slice(0, 8)
            .map(row => row.padEnd(8, '0').slice(0, 8))
            .join(',');
        return `MATRIX_SHOW:${pattern}`;
    }
    case 'sejongArduino_matrixOff': return 'MATRIX_OFF';
    // ESP32-S3
    case 'sejongEsp32S3_pinMode': return `ESP32_PIN_MODE:${m('PIN', '0')}:${m('MODE', 'OUTPUT')}`;
    case 'sejongEsp32S3_digitalWrite':
        return `ESP32_DWRITE:${m('PIN', '0')}:${m('LEVEL', 'LOW') === 'HIGH' ? 1 : 0}`;
    case 'sejongEsp32S3_pwmWrite':
        return `ESP32_PWM:${m('PIN', '0')}:${clamp(n('VALUE', 512), 0, 1023)}`;
    case 'sejongEsp32S3_serialWrite':
        return `ESP32_SERIAL_WRITE:${m('PORT', 'serial0')}:${m('MODE', '문자열')}:` +
            `${m('NEWLINE', '줄바꿈') === '줄바꿈' ? 1 : 0}:${s('TEXT', 'hello')}`;
    case 'sejongEsp32S3_serial1Setup':
        return `ESP32_SERIAL1:${m('RX', '0')}:${m('TX', '1')}:${m('BAUD', '9600')}`;
    case 'sejongEsp32S3_screenInit': return `ESP32_SCREEN_INIT:${m('DIR', '0')}`;
    case 'sejongEsp32S3_cameraShow':
        return `ESP32_CAMERA_SHOW:${m('STATE', '켜기') === '켜기' ? 1 : 0}`;
    case 'sejongEsp32S3_screenClear': return 'ESP32_SCREEN_CLEAR';
    case 'sejongEsp32S3_screenFlush': return 'ESP32_SCREEN_FLUSH';
    case 'sejongEsp32S3_screenTextLine':
        return `ESP32_SCREEN_TEXT_LINE:${m('LINE', '1')}:${s('COLOR', '#0000ff')}:${s('TEXT', 'SEJONGLAB')}`;
    case 'sejongEsp32S3_screenClearLine': return `ESP32_SCREEN_CLEAR_LINE:${m('LINE', '1')}`;
    case 'sejongEsp32S3_ledOn': return `ESP32_LED_ON:${m('INDEX', '0')}:${s('COLOR', '#ff0000')}`;
    case 'sejongEsp32S3_ledOff': return `ESP32_LED_OFF:${m('INDEX', '0')}`;
    case 'sejongEsp32S3_ledBrightness': return `ESP32_LED_BRIGHT:${clamp(n('LEVEL', 9), 0, 9)}`;
    case 'sejongEsp32S3_musicPlay': return `ESP32_MUSIC:${s('SONG', 'DADADADUM')}`;
    case 'sejongEsp32S3_musicStop': return 'ESP32_MUSIC_STOP';
    case 'sejongEsp32S3_notePlay': return `ESP32_NOTE:${s('NOTE', '낮은 C/C3')}:${m('BEATS', '1')}`;
    case 'sejongEsp32S3_aiMode': return `ESP32_AI_MODE:${s('MODE', '얼굴 감지')}`;
    case 'sejongEsp32S3_faceLearn': return 'ESP32_FACE_LEARN';
    case 'sejongEsp32S3_ttsSpeak': return `ESP32_TTS:${s('TEXT', '안녕')}`;
    // ESP32 (basic board sensors)
    case 'sejongEsp32Basic_pinMode':
        return `E32_PIN_MODE:${m('PIN', '2')}:${m('MODE', 'OUTPUT')}`;
    case 'sejongEsp32Basic_digitalWrite':
        return `E32_DWRITE:${m('PIN', '2')}:${m('LEVEL', '1') === '0' ? 0 : 1}`;
    case 'sejongEsp32Basic_pwmWrite':
        return `E32_PWM:${m('PIN', '2')}:${clamp(n('VALUE', 128), 0, 255)}`;
    case 'sejongEsp32Basic_neoInit':
        return `E32_NEO_INIT:${m('PIN', '14')}:${clamp(n('COUNT', 12), 1, 300)}`;
    case 'sejongEsp32Basic_neoSet':
        return `E32_NEO_SET:${clamp(n('INDEX', 0), 0, 299)}:${s('COLOR', '#ffffff')}`;
    case 'sejongEsp32Basic_neoSetRgb':
        return `E32_NEO_SET_RGB:${clamp(n('INDEX', 0), 0, 299)}:${clamp(n('R', 255), 0, 255)}:` +
            `${clamp(n('G', 255), 0, 255)}:${clamp(n('B', 255), 0, 255)}`;
    case 'sejongEsp32Basic_neoAll':
        return `E32_NEO_ALL:${s('COLOR', '#ffffff')}`;
    case 'sejongEsp32Basic_neoOff': return 'E32_NEO_OFF';
    case 'sejongEsp32Basic_neoBrightness':
        return `E32_NEO_BRIGHT:${clamp(n('LEVEL', 255), 0, 255)}`;
    case 'sejongEsp32Basic_oledInit':
        return `E32_OLED_INIT:${m('SDA', '22')}:${m('SCL', '21')}`;
    case 'sejongEsp32Basic_oledText':
        return `E32_OLED_TEXT:${clamp(n('X', 10), 0, 127)}:${clamp(n('Y', 20), 0, 63)}:` +
            `${s('TEXT', 'SEJONGLAB')}`;
    case 'sejongEsp32Basic_oledClear': return 'E32_OLED_CLEAR';
    case 'sejongEsp32Basic_colorInit':
        return `E32_COLOR_INIT:${m('SCL', '16')}:${m('SDA', '17')}`;
    case 'sejongEsp32Basic_bleInit':
        return `E32_BLE_INIT:${s('NAME', 'SEJONGLAB')}`;
    case 'sejongEsp32Basic_bleSend':
        return `E32_BLE_SEND:${s('TEXT', 'hello')}`;
    // HuskyLens (through Arduino/ESP32 board)
    case 'sejongHuskyLens_init': return `HL_INIT:${m('MODE', 'I2C')}`;
    case 'sejongHuskyLens_switchAlgorithm': return `HL_ALGORITHM:${clamp(n('ALGO', 0), 0, 6)}`;
    case 'sejongHuskyLens_requestData': return 'HL_REQUEST';
    case 'sejongHuskyLens_learnOnce': return `HL_LEARN:${clamp(n('ID', 1), 1, 255)}`;
    case 'sejongHuskyLens_forgetAll': return 'HL_FORGET';
    case 'sejongHuskyLens_nameId':
        return `HL_NAME:${clamp(n('ID', 1), 1, 255)}:${s('NAME', '세종랩')}`;
    case 'sejongHuskyLens_showText':
        return `HL_TEXT:${clamp(n('X', 230), 0, 320)}:${clamp(n('Y', 35), 0, 240)}:${s('TEXT', '세종랩')}`;
    case 'sejongHuskyLens_clearText': return 'HL_TEXT_CLEAR';
    case 'sejongHuskyLens_takePhoto': return `HL_PHOTO:${m('KIND', 'photo')}`;
    case 'sejongHuskyLens_modelSaveLoad':
        return `HL_MODEL:${m('MODE', 'save')}:${clamp(n('N', 0), 0, 4)}`;
    // Wi-Fi / HTTP (board-side, ESP32 family)
    case 'sejongWifi_wifiConnect':
        return `NET_WIFI_CONNECT:${r('SSID', 'yourSSID')}\t${r('PASS', 'yourPASSWD')}`;
    case 'sejongWifi_wifiDisconnect': return 'NET_WIFI_DISCONNECT';
    case 'sejongWifi_wifiAp':
        return `NET_WIFI_AP:${r('SSID', 'yourSSID')}\t${r('PASS', 'yourPASSWD')}`;
    case 'sejongWifi_httpParam':
        return `NET_HTTP_PARAM:${r('KEY', 'key')}\t${r('VALUE', 'value')}`;
    case 'sejongWifi_httpHeader':
        return `NET_HTTP_HEADER:${r('TEXT', 'Content-Type: application/json')}`;
    case 'sejongWifi_httpRequest':
        return `NET_HTTP_REQUEST:${m('METHOD', 'GET')}:` +
            `${clamp(n('TIMEOUT', 10000), 1000, 60000)}:${r('URL', 'https://example.com')}`;
    default:
        return null;
    }
};

const convertStack = (blocks, firstId, ctx) => {
    const lines = [];
    let id = firstId;
    while (id && blocks[id]) {
        lines.push(...convertBlock(blocks, blocks[id], ctx));
        id = blocks[id].next;
    }
    return lines;
};

const substack = (blocks, block, name, ctx) => {
    const input = block.inputs && block.inputs[name];
    if (!input || !input.block) return [];
    return convertStack(blocks, input.block, ctx);
};

const convertBlock = (blocks, block, ctx) => {
    const op = block.opcode;
    switch (op) {
    case 'event_whenflagclicked':
    case 'sejongEsp32Basic_whenStart':
    case 'sejongEsp32S3_whenStart':
    case 'sejongMicrobit_whenStart':
    case 'sejongArduino_whenStart':
    case 'sejongHuskyLens_whenStart':
        return [];
    case 'control_wait':
        return [`WAIT:${Math.round(num(blocks, block, 'DURATION', 1) * 1000)}`];
    case 'control_repeat':
        return [
            `REPEAT:${clamp(num(blocks, block, 'TIMES', 10), 0, 100000)}`,
            ...substack(blocks, block, 'SUBSTACK', ctx),
            'END'
        ];
    case 'control_forever':
        return ['FOREVER', ...substack(blocks, block, 'SUBSTACK', ctx), 'END'];
    case 'control_if':
    case 'control_if_else': {
        const cond = conditionExpr(blocks, inputBlock(blocks, block, 'CONDITION'));
        if (!cond) {
            ctx.unsupported.push(op);
            return substack(blocks, block, 'SUBSTACK', ctx);
        }
        const lines = [`IF:${cond}`, ...substack(blocks, block, 'SUBSTACK', ctx)];
        if (op === 'control_if_else') {
            lines.push('ELSE', ...substack(blocks, block, 'SUBSTACK2', ctx));
        }
        lines.push('END');
        return lines;
    }
    case 'control_wait_until': {
        const cond = conditionExpr(blocks, inputBlock(blocks, block, 'CONDITION'));
        if (!cond) {
            ctx.unsupported.push(op);
            return [];
        }
        return [`UNTIL:${cond}`];
    }
    case 'control_repeat_until': {
        const cond = conditionExpr(blocks, inputBlock(blocks, block, 'CONDITION'));
        if (!cond) {
            ctx.unsupported.push(op);
            return substack(blocks, block, 'SUBSTACK', ctx);
        }
        return [
            'FOREVER',
            `IF:${cond}`,
            'BREAK',
            'END',
            ...substack(blocks, block, 'SUBSTACK', ctx),
            'END'
        ];
    }
    case 'control_stop':
        return ['BREAK'];
    default: {
        const command = deviceCommand(blocks, block);
        if (command) return [`CMD:${command}`];
        ctx.unsupported.push(op);
        return [];
    }
    }
};

// Upload/download-mode entry points, in priority order: the board
// "start" hat is the standard entry for every board; the green-flag
// stack is accepted too so realtime projects convert unchanged.
const boardStartOpcodes = [
    'sejongEsp32Basic_whenStart',
    'sejongEsp32S3_whenStart',
    'sejongArduino_whenStart',
    'sejongHuskyLens_whenStart',
    'sejongMicrobit_whenStart'
];

/**
 * Build a stored program from the board start stack, else the
 * green-flag stack, else the first device stack.
 * @returns {{lines: string[], unsupported: string[]}}
 */
const generateProgram = vm => {
    const ctx = {unsupported: []};
    const targets = (vm && vm.runtime && vm.runtime.targets) || [];
    const findStack = predicate => {
        for (const target of targets) {
            const blocks = (target.blocks && target.blocks._blocks) || {};
            const topLevel = Object.values(blocks).filter(block => block.topLevel);
            const found = topLevel.find(predicate);
            if (found) return {blocks, startId: found.id};
        }
        return null;
    };
    const chosen = findStack(block => boardStartOpcodes.includes(block.opcode)) ||
        findStack(block => block.opcode === 'event_whenflagclicked') ||
        findStack(block =>
            block.opcode.startsWith('sejongArduino_') ||
            block.opcode.startsWith('sejongEsp32Basic_') ||
            block.opcode.startsWith('sejongEsp32S3_') ||
            block.opcode.startsWith('sejongWifi_') ||
            block.opcode.startsWith('sejongHuskyLens_'));
    if (!chosen) return {lines: [], unsupported: []};
    const lines = convertStack(chosen.blocks, chosen.startId, ctx);
    return {lines, unsupported: [...new Set(ctx.unsupported)]};
};

export {generateProgram};
