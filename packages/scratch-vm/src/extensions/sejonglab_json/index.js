const ArgumentType = require('../../extension-support/argument-type');
const BlockType = require('../../extension-support/block-type');
const Cast = require('../../util/cast');
const formatMessage = require('format-message');

/**
 * SejongLab JSON extension. Pure JavaScript blocks for reading values out
 * of a JSON text by a dotted path such as "user.name" or "list[0]".
 * All block labels are Korean.
 */
const MISSING = {};

const parseJson = text => {
    try {
        return JSON.parse(Cast.toString(text));
    } catch {
        return MISSING;
    }
};

const lookup = (root, path) => {
    if (root === MISSING) return MISSING;
    const keys = Cast.toString(path)
        .replace(/\[(\d+)\]/g, '.$1')
        .split('.')
        .map(key => key.trim())
        .filter(key => key !== '');
    let current = root;
    for (const key of keys) {
        if (current === null || typeof current !== 'object') return MISSING;
        if (!Object.prototype.hasOwnProperty.call(current, key)) return MISSING;
        current = current[key];
    }
    return current;
};

const rep = (opcode, text, args) => ({
    opcode,
    blockType: BlockType.REPORTER,
    text,
    arguments: args
});
const bool = (opcode, text, args) => ({
    opcode,
    blockType: BlockType.BOOLEAN,
    text,
    arguments: args
});
const pathArg = defaultValue => ({type: ArgumentType.STRING, defaultValue});
const jsonArg = defaultValue => ({type: ArgumentType.STRING, defaultValue});

class SejongLabJsonBlocks {
    getInfo () {
        return {
            id: 'sejongJson',
            name: formatMessage({
                id: 'sejongJson.categoryName',
                default: '세종랩 JSON',
                description: 'Label for the SejongLab JSON extension category'
            }),
            color1: '#2B8A3E',
            color2: '#237032',
            color3: '#1B5E20',
            blocks: [
                rep('readString', 'JSON에서 [PATH] 문자열 읽기 [JSON]', {
                    PATH: pathArg('user.name'),
                    JSON: jsonArg('{"user":{"name":"세종"}}')
                }),
                bool('hasPath', 'JSON에 [PATH] 있습니까? [JSON]', {
                    PATH: pathArg('user.name'),
                    JSON: jsonArg('{"user":{"name":"세종"}}')
                }),
                rep('readNumber', 'JSON에서 [PATH] 숫자 읽기 [JSON]', {
                    PATH: pathArg('age'),
                    JSON: jsonArg('{"age":18}')
                }),
                bool('readBoolean', 'JSON에서 [PATH] 참입니까? [JSON]', {
                    PATH: pathArg('ok'),
                    JSON: jsonArg('{"ok":true}')
                }),
                rep('readLength', 'JSON에서 [PATH] 길이 [JSON]', {
                    PATH: pathArg('list'),
                    JSON: jsonArg('{"list":["가","나","다"]}')
                })
            ]
        };
    }

    readString (args) {
        const value = lookup(parseJson(args.JSON), args.PATH);
        if (value === MISSING) return '';
        if (value !== null && typeof value === 'object') return JSON.stringify(value);
        return Cast.toString(value);
    }

    hasPath (args) {
        return lookup(parseJson(args.JSON), args.PATH) !== MISSING;
    }

    readNumber (args) {
        const value = lookup(parseJson(args.JSON), args.PATH);
        return Cast.toNumber(value);
    }

    readBoolean (args) {
        const value = lookup(parseJson(args.JSON), args.PATH);
        return value === true || value === 'true' || value === 1;
    }

    readLength (args) {
        const value = lookup(parseJson(args.JSON), args.PATH);
        if (Array.isArray(value) || typeof value === 'string') return value.length;
        if (value !== null && typeof value === 'object') return Object.keys(value).length;
        return 0;
    }
}

module.exports = SejongLabJsonBlocks;
