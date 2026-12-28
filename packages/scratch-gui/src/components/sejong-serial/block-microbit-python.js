/**
 * Convert micro:bit V2 blocks to a standalone MicroPython program for
 * download mode. The result becomes main.py inside a MicroPython .hex
 * (see microbit-hex.js); the student copies that .hex to the MICROBIT
 * drive and the board runs it on power-up without the platform.
 * (Realtime mode instead sends MB_ commands over USB Web Serial.)
 * Unsupported blocks are collected and reported.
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

const pyStr = value => `'${String(value)
    .replace(/\\/g, '\\\\')
    .replace(/'/g, "\\'")}'`;

/** Map a reporter/boolean block to a MicroPython expression. */
const sensorExpr = (blocks, block) => {
    if (!block) return null;
    const m = (name, fallback) => menu(blocks, block, name, fallback);
    switch (block.opcode) {
    case 'sejongMicrobit_buttonPressed': {
        const btn = m('BTN', 'A');
        return btn === 'AB' ?
            '(button_a.is_pressed() and button_b.is_pressed())' :
            `button_${btn.toLowerCase()}.is_pressed()`;
    }
    case 'sejongMicrobit_pinTouched':
        return `pin${m('PIN', '0')}.is_touched()`;
    case 'sejongMicrobit_logoTouched':
        return 'pin_logo.is_touched()';
    case 'sejongMicrobit_gestureIs':
        return `accelerometer.current_gesture() == ${pyStr(m('POSE', 'face up'))}`;
    case 'sejongMicrobit_lightLevel':
        return 'display.read_light_level()';
    case 'sejongMicrobit_compassHeading':
        return 'compass.heading()';
    case 'sejongMicrobit_temperature':
        return 'temperature()';
    case 'sejongMicrobit_acceleration':
        return `accelerometer.get_${m('AXIS', 'x')}()`;
    case 'sejongMicrobit_magnetic':
        return `compass.get_${m('AXIS', 'x')}() // 1000`;
    case 'sejongMicrobit_soundLevel':
        return 'microphone.sound_level()';
    case 'sejongMicrobit_digitalRead':
        return `pin${m('PIN', '0')}.read_digital()`;
    case 'sejongMicrobit_analogRead':
        return `pin${m('PIN', '0')}.read_analog()`;
    case 'sejongMicrobit_millis':
        return 'running_time()';
    default:
        return null;
    }
};

const compareOps = {operator_gt: '>', operator_lt: '<', operator_equals: '=='};

const conditionExpr = (blocks, block) => {
    if (!block) return null;
    if (compareOps[block.opcode]) {
        const leftExpr = sensorExpr(blocks, inputBlock(blocks, block, 'OPERAND1'));
        const rightExpr = sensorExpr(blocks, inputBlock(blocks, block, 'OPERAND2'));
        if (leftExpr && !rightExpr) {
            return `${leftExpr} ${compareOps[block.opcode]} ${num(blocks, block, 'OPERAND2', 0)}`;
        }
        if (rightExpr && !leftExpr) {
            const flipped = {'>': '<', '<': '>', '==': '=='}[compareOps[block.opcode]];
            return `${rightExpr} ${flipped} ${num(blocks, block, 'OPERAND1', 0)}`;
        }
        return null;
    }
    return sensorExpr(blocks, block);
};

const convertStack = (blocks, firstId, level, ctx) => {
    const lines = [];
    let id = firstId;
    while (id && blocks[id]) {
        lines.push(...convertBlock(blocks, blocks[id], level, ctx));
        id = blocks[id].next;
    }
    return lines;
};

const substack = (blocks, block, name, level, ctx) => {
    const input = block.inputs && block.inputs[name];
    if (!input || !input.block) return [`${'    '.repeat(level)}pass`];
    const lines = convertStack(blocks, input.block, level, ctx);
    return lines.length ? lines : [`${'    '.repeat(level)}pass`];
};

const convertBlock = (blocks, block, level, ctx) => {
    const op = block.opcode;
    const pad = '    '.repeat(level);
    const one = text => [`${pad}${text}`];
    const m = (name, fallback) => menu(blocks, block, name, fallback);
    const n = (name, fallback) => num(blocks, block, name, fallback);
    const musicPin = () => {
        const pin = m('PIN', 'speaker');
        return pin === 'speaker' ? '' : `, pin=pin${pin}`;
    };
    switch (op) {
    case 'event_whenflagclicked':
    case 'sejongMicrobit_whenStart':
        return [];
    case 'control_wait':
        return one(`sleep(${Math.round(n('DURATION', 1) * 1000)})`);
    case 'control_repeat':
        return [
            `${pad}for _ in range(${Math.round(n('TIMES', 10))}):`,
            ...substack(blocks, block, 'SUBSTACK', level + 1, ctx)
        ];
    case 'control_forever':
        return [`${pad}while True:`, ...substack(blocks, block, 'SUBSTACK', level + 1, ctx)];
    case 'control_if':
    case 'control_if_else': {
        const cond = conditionExpr(blocks, inputBlock(blocks, block, 'CONDITION'));
        if (!cond) {
            ctx.unsupported.push(op);
            return substack(blocks, block, 'SUBSTACK', level, ctx);
        }
        const lines = [
            `${pad}if ${cond}:`,
            ...substack(blocks, block, 'SUBSTACK', level + 1, ctx)
        ];
        if (op === 'control_if_else') {
            lines.push(`${pad}else:`, ...substack(blocks, block, 'SUBSTACK2', level + 1, ctx));
        }
        return lines;
    }
    case 'control_wait_until': {
        const cond = conditionExpr(blocks, inputBlock(blocks, block, 'CONDITION'));
        if (!cond) {
            ctx.unsupported.push(op);
            return [];
        }
        return [`${pad}while not (${cond}):`, `${pad}    sleep(50)`];
    }
    case 'control_repeat_until': {
        const cond = conditionExpr(blocks, inputBlock(blocks, block, 'CONDITION'));
        if (!cond) {
            ctx.unsupported.push(op);
            return substack(blocks, block, 'SUBSTACK', level, ctx);
        }
        return [
            `${pad}while not (${cond}):`,
            ...substack(blocks, block, 'SUBSTACK', level + 1, ctx)
        ];
    }
    case 'sejongMicrobit_matrixShow': {
        const rawPattern = str(blocks, block, 'PATTERN', '0101011111111110111000100')
            .replace(/[^0-9,]/g, '');
        const rows = (rawPattern.includes(',') ? rawPattern.split(',') :
            (rawPattern.padEnd(25, '0').match(/.{5}/g) || []))
            .map(row => row
                .replace(/[^0-9]/g, '')
                .padEnd(5, '0')
                .slice(0, 5)
                .split('')
                .map(c => (c === '0' ? '0' : '9'))
                .join(''));
        while (rows.length < 5) rows.push('00000');
        return one(`display.show(Image(${pyStr(rows.slice(0, 5).join(':'))}))`);
    }
    case 'sejongMicrobit_matrixText':
        return one(`display.scroll(${pyStr(str(blocks, block, 'TEXT', 'hello'))})`);
    case 'sejongMicrobit_matrixStop':
    case 'sejongMicrobit_matrixClear':
        return one('display.clear()');
    case 'sejongMicrobit_matrixPixel':
        return one(`display.set_pixel(${m('X', '0')}, ${m('Y', '0')}, ${m('STATE', '1') === '1' ? 9 : 0})`);
    case 'sejongMicrobit_matrixEnable':
        return one(m('STATE', '1') === '1' ? 'display.on()' : 'display.off()');
    case 'sejongMicrobit_matrixBrightness':
        ctx.unsupported.push(op);
        return one(`# 밝기 ${m('LEVEL', '9')} 설정은 다운로드 모드에서 그림 밝기로 대신하세요`);
    case 'sejongMicrobit_musicPlay':
        return one(`music.play(music.${m('SONG', 'DADADADUM')}${musicPin()}, wait=False)`);
    case 'sejongMicrobit_musicPlayWait':
        return one(`music.play(music.${m('SONG', 'DADADADUM')}${musicPin()}, wait=True)`);
    case 'sejongMicrobit_notePlay':
        return one(`music.play([${pyStr(`${m('NOTE', 'c3')}:${m('BEATS', '1')}`)}]${musicPin()}, wait=False)`);
    case 'sejongMicrobit_bpmSet':
        return one(`music.set_tempo(bpm=${Math.round(n('BPM', 120))})`);
    case 'sejongMicrobit_bpmChange':
        return one(`music.set_tempo(bpm=music.get_tempo()[1] + ${Math.round(n('DELTA', 20))})`);
    case 'sejongMicrobit_musicStop':
        return one('music.stop()');
    case 'sejongMicrobit_volumeSet':
        return one(`set_volume(${Math.max(0, Math.min(255, Math.round(n('VOL', 255))))})`);
    case 'sejongMicrobit_pinMode': {
        const mode = m('MODE', 'OUTPUT');
        if (mode === 'INPUT_PULLUP') return one(`pin${m('PIN', '0')}.set_pull(pin${m('PIN', '0')}.PULL_UP)`);
        if (mode === 'INPUT_PULLDOWN') return one(`pin${m('PIN', '0')}.set_pull(pin${m('PIN', '0')}.PULL_DOWN)`);
        if (mode === 'INPUT') return one(`pin${m('PIN', '0')}.set_pull(pin${m('PIN', '0')}.NO_PULL)`);
        return one(`# 핀 ${m('PIN', '0')} 출력 모드 (쓰기 블록에서 자동 설정)`);
    }
    case 'sejongMicrobit_digitalWrite':
        return one(`pin${m('PIN', '0')}.write_digital(${m('LEVEL', '0')})`);
    case 'sejongMicrobit_analogWrite':
        return one(`pin${m('PIN', '0')}.write_analog(${Math.round(n('VALUE', 666))})`);
    case 'sejongMicrobit_serialWrite':
        return one(`print(${pyStr(str(blocks, block, 'TEXT', '안녕'))})`);
    case 'sejongMicrobit_compassCalibrate':
        return one('compass.calibrate()');
    case 'sejongMicrobit_radioGroup':
        ctx.radio = true;
        return one(`radio.config(group=${Math.round(n('GROUP', 7))})`);
    case 'sejongMicrobit_radioEnable':
        ctx.radio = true;
        return one(m('STATE', '1') === '1' ? 'radio.on()' : 'radio.off()');
    case 'sejongMicrobit_radioSend':
        ctx.radio = true;
        return [
            `${pad}radio.on()`,
            `${pad}radio.send(${pyStr(str(blocks, block, 'TEXT', '안녕'))})`
        ];
    default:
        ctx.unsupported.push(op);
        return one(`# 미지원 블록(다운로드 변환): ${op}`);
    }
};

/**
 * Build a MicroPython program from the micro:bit start stack (the
 * upload-mode entry point), else the green-flag stack, else the
 * first micro:bit stack.
 * @returns {{code: string, unsupported: string[]} | null} null when the
 * project has no micro:bit blocks.
 */
const generateMicrobitPython = vm => {
    const targets = (vm && vm.runtime && vm.runtime.targets) || [];
    let hasMicrobit = false;
    for (const target of targets) {
        const blocks = (target.blocks && target.blocks._blocks) || {};
        if (Object.values(blocks).some(block => block.opcode.startsWith('sejongMicrobit_'))) {
            hasMicrobit = true;
        }
    }
    const findStack = predicate => {
        for (const target of targets) {
            const blocks = (target.blocks && target.blocks._blocks) || {};
            const topLevel = Object.values(blocks).filter(block => block.topLevel);
            const found = topLevel.find(predicate);
            if (found) return {blocks, startId: found.id};
        }
        return null;
    };
    const chosen = findStack(block => block.opcode === 'sejongMicrobit_whenStart') ||
        findStack(block => block.opcode === 'event_whenflagclicked') ||
        findStack(block => block.opcode.startsWith('sejongMicrobit_'));
    if (!hasMicrobit || !chosen) return null;
    const ctx = {unsupported: [], radio: false};
    const body = convertStack(chosen.blocks, chosen.startId, 0, ctx);
    const header = [
        '# 세종랩 플랫폼 다운로드 모드에서 변환된 마이크로비트 V2 프로그램입니다.',
        'from microbit import *',
        'import music',
        'speaker.on()',
        'set_volume(255)'
    ];
    if (ctx.radio) header.push('import radio');
    return {
        code: [...header, '', ...(body.length ? body : ['# 블록을 배치하면 여기에 변환됩니다.']), ''].join('\n'),
        unsupported: [...new Set(ctx.unsupported)]
    };
};

export {generateMicrobitPython};
