/**
 * Convert SejongLab board blocks (+ basic control blocks) to an Arduino
 * C++ sketch for upload mode. Unsupported blocks become comments.
 * Input values are read from shadow blocks / fields; reporter inputs are
 * emitted as a placeholder comment value.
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

const num = (blocks, block, name, fallback) => {
    const value = Number(inputValue(blocks, block, name, fallback));
    return Number.isNaN(value) ? fallback : value;
};

const str = (blocks, block, name, fallback) =>
    String(inputValue(blocks, block, name, fallback)).replace(/"/g, '\\"');

const menu = (blocks, block, name, fallback) =>
    String(inputValue(blocks, block, name, fallback));

const indent = (lines, level) => lines.map(line => `${'    '.repeat(level)}${line}`);

const convertStack = (blocks, firstId, level, ctx) => {
    const lines = [];
    let id = firstId;
    while (id && blocks[id]) {
        const block = blocks[id];
        lines.push(...convertBlock(blocks, block, level, ctx));
        id = block.next;
    }
    return lines;
};

const substack = (blocks, block, name, level, ctx) => {
    const input = block.inputs && block.inputs[name];
    if (!input || !input.block) return [];
    return convertStack(blocks, input.block, level, ctx);
};

const convertBlock = (blocks, block, level, ctx) => {
    const op = block.opcode;
    const pad = '    '.repeat(level);
    const one = text => [`${pad}${text}`];
    switch (op) {
    case 'event_whenflagclicked':
    case 'sejongEsp32Basic_whenStart':
    case 'sejongEsp32S3_whenStart':
    case 'sejongArduino_whenStart':
    case 'sejongHuskyLens_whenStart':
        return [];
    case 'control_wait':
        return one(`delay(${Math.round(num(blocks, block, 'DURATION', 1) * 1000)});`);
    case 'control_repeat': {
        const times = num(blocks, block, 'TIMES', 10);
        return [
            `${pad}for (int i = 0; i < ${times}; i++) {`,
            ...substack(blocks, block, 'SUBSTACK', level + 1, ctx),
            `${pad}}`
        ];
    }
    case 'control_forever':
        return [
            `${pad}while (true) {`,
            ...substack(blocks, block, 'SUBSTACK', level + 1, ctx),
            `${pad}}`
        ];
    case 'control_if':
        return [
            `${pad}if (/* 조건 */ true) {`,
            ...substack(blocks, block, 'SUBSTACK', level + 1, ctx),
            `${pad}}`
        ];
    case 'control_if_else':
        return [
            `${pad}if (/* 조건 */ true) {`,
            ...substack(blocks, block, 'SUBSTACK', level + 1, ctx),
            `${pad}} else {`,
            ...substack(blocks, block, 'SUBSTACK2', level + 1, ctx),
            `${pad}}`
        ];
    case 'sejongArduino_digitalWrite': {
        const pin = num(blocks, block, 'PIN', 6);
        const state = menu(blocks, block, 'STATE', '1') === '0' ? 'LOW' : 'HIGH';
        ctx.setup.push(`pinMode(${pin}, OUTPUT);`);
        return one(`digitalWrite(${pin}, ${state});`);
    }
    case 'sejongArduino_led6On':
    case 'sejongArduino_led6Off': {
        const pin = Number(menu(blocks, block, 'PIN', '6'));
        ctx.setup.push(`pinMode(${pin}, OUTPUT);`);
        return one(`digitalWrite(${pin}, ${op.endsWith('On') ? 'HIGH' : 'LOW'});`);
    }
    case 'sejongArduino_servoWrite': {
        const pin = num(blocks, block, 'PIN', 8);
        ctx.servos.add(pin);
        return one(`servo${pin}.write(${num(blocks, block, 'ANGLE', 90)});`);
    }
    case 'sejongArduino_servoUse': {
        const pin = Number(menu(blocks, block, 'PIN', '8'));
        ctx.servos.add(pin);
        return one(`// 서보모터 ${menu(blocks, block, 'SERVO', '1')} 사용 (핀 ${pin})`);
    }
    case 'sejongArduino_servoMove': {
        const n = Number(menu(blocks, block, 'SERVO', '1'));
        const pin = [8, 9, 10, 11][n - 1] || 8;
        ctx.servos.add(pin);
        return one(`servo${pin}.write(${num(blocks, block, 'ANGLE', 90)});`);
    }
    case 'sejongArduino_buzzer': {
        const pin = Number(menu(blocks, block, 'PIN', '5'));
        const freq = Number(menu(blocks, block, 'NOTE', '370'));
        const beats = num(blocks, block, 'BEATS', 1);
        return one(`tone(${pin}, ${freq}, ${Math.round(beats * 500)}); delay(${Math.round(beats * 500)});`);
    }
    case 'sejongArduino_rgbLed': {
        const rp = Number(menu(blocks, block, 'RPIN', '9'));
        const gp = Number(menu(blocks, block, 'GPIN', '10'));
        const bp = Number(menu(blocks, block, 'BPIN', '11'));
        return [
            `${pad}analogWrite(${rp}, ${num(blocks, block, 'R', 100)});`,
            `${pad}analogWrite(${gp}, ${num(blocks, block, 'G', 100)});`,
            `${pad}analogWrite(${bp}, ${num(blocks, block, 'B', 100)});`
        ];
    }
    case 'sejongArduino_motor1':
    case 'sejongArduino_motor2': {
        const en = Number(menu(blocks, block, 'EN', op.endsWith('1') ? '5' : '6'));
        const in1 = Number(menu(blocks, block, 'IN1', op.endsWith('1') ? '7' : '12'));
        const in2 = Number(menu(blocks, block, 'IN2', op.endsWith('1') ? '8' : '13'));
        const dir = menu(blocks, block, 'DIR', '1') === '1';
        ctx.setup.push(`pinMode(${en}, OUTPUT); pinMode(${in1}, OUTPUT); pinMode(${in2}, OUTPUT);`);
        return [
            `${pad}digitalWrite(${in1}, ${dir ? 'HIGH' : 'LOW'});`,
            `${pad}digitalWrite(${in2}, ${dir ? 'LOW' : 'HIGH'});`,
            `${pad}analogWrite(${en}, ${num(blocks, block, 'SPEED', 0)});`
        ];
    }
    case 'sejongArduino_lcdInit':
        ctx.lcd = menu(blocks, block, 'ADDR', '0x27');
        return one('// LCD 초기화는 setup()에서 수행');
    case 'sejongArduino_lcdCursor':
        return one(`lcd.setCursor(${menu(blocks, block, 'COL', '0')}, ${menu(blocks, block, 'ROW', '0')});`);
    case 'sejongArduino_lcdText':
        return one(`lcd.print("${str(blocks, block, 'TEXT', 'sejonglab')}");`);
    case 'sejongArduino_lcdNumber':
        return one(`lcd.print(${num(blocks, block, 'NUM', 0)});`);
    case 'sejongArduino_lcdClear':
        return one('lcd.clear();');
    case 'sejongArduino_ultraSetup':
        ctx.ultra = {
            trig: Number(menu(blocks, block, 'TRIG', '13')),
            echo: Number(menu(blocks, block, 'ECHO', '12'))
        };
        return one('// 초음파센서 핀 설정은 setup()에서 수행');
    case 'sejongEsp32S3_digitalWrite': {
        const pin = Number(menu(blocks, block, 'PIN', '0'));
        const level2 = menu(blocks, block, 'LEVEL', 'LOW');
        ctx.setup.push(`pinMode(${pin}, OUTPUT);`);
        return one(`digitalWrite(${pin}, ${level2});`);
    }
    case 'sejongEsp32S3_pinMode': {
        const pin = Number(menu(blocks, block, 'PIN', '0'));
        return one(`pinMode(${pin}, ${menu(blocks, block, 'MODE', 'OUTPUT')});`);
    }
    case 'sejongEsp32S3_pwmWrite': {
        const pin = Number(menu(blocks, block, 'PIN', '0'));
        return one(`ledcAttach(${pin}, 5000, 10); ledcWrite(${pin}, ${num(blocks, block, 'VALUE', 512)});`);
    }
    case 'sejongEsp32S3_serialWrite':
        return one(`Serial.println("${str(blocks, block, 'TEXT', 'hello')}");`);
    default:
        if (op.startsWith('sejongArduino_') || op.startsWith('sejongEsp32S3_')) {
            return one(`// 미지원 블록(업로드 변환): ${op}`);
        }
        return one(`// 미지원 블록: ${op}`);
    }
};

const generateSketch = vm => {
    const ctx = {setup: [], servos: new Set(), lcd: null, ultra: null};
    const body = [];
    const targets = (vm && vm.runtime && vm.runtime.targets) || [];
    targets.forEach(target => {
        const blocks = (target.blocks && target.blocks._blocks) || {};
        Object.values(blocks)
            .filter(block => block.topLevel)
            .forEach(block => {
                if (block.opcode === 'event_whenflagclicked' ||
                    block.opcode === 'sejongEsp32Basic_whenStart' ||
                    block.opcode === 'sejongEsp32S3_whenStart' ||
                    block.opcode === 'sejongArduino_whenStart' ||
                    block.opcode === 'sejongHuskyLens_whenStart' ||
                    block.opcode.startsWith('sejongArduino_') ||
                    block.opcode.startsWith('sejongEsp32Basic_') ||
                    block.opcode.startsWith('sejongEsp32S3_')) {
                    body.push(...convertStack(blocks, block.id, 1, ctx));
                }
            });
    });

    const header = [
        '// 세종랩 플랫폼 업로드 모드에서 변환된 스케치입니다.',
        '// Arduino IDE에서 보드를 선택하고 업로드하세요.',
        '#include <Servo.h>'
    ];
    if (ctx.lcd) header.push('#include <LiquidCrystal_I2C.h> // 라이브러리 설치 필요');
    ctx.servos.forEach(pin => header.push(`Servo servo${pin};`));
    if (ctx.lcd) header.push(`LiquidCrystal_I2C lcd(${ctx.lcd}, 16, 2);`);
    if (ctx.ultra) {
        header.push(`const int ULTRA_TRIG = ${ctx.ultra.trig};`);
        header.push(`const int ULTRA_ECHO = ${ctx.ultra.echo};`);
    }

    const setupLines = ['Serial.begin(115200);'];
    ctx.servos.forEach(pin => setupLines.push(`servo${pin}.attach(${pin});`));
    if (ctx.lcd) setupLines.push('lcd.init();', 'lcd.backlight();');
    if (ctx.ultra) {
        setupLines.push('pinMode(ULTRA_TRIG, OUTPUT);', 'pinMode(ULTRA_ECHO, INPUT);');
    }
    [...new Set(ctx.setup)].forEach(line => setupLines.push(line));

    return [
        ...header,
        '',
        'void setup() {',
        ...indent(setupLines, 1),
        '}',
        '',
        'void loop() {',
        ...(body.length ? body : ['    // 블록을 배치하면 여기에 변환됩니다.']),
        '    delay(10);',
        '}',
        ''
    ].join('\n');
};

export {generateSketch};
