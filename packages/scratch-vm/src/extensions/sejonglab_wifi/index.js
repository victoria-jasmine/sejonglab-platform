const ArgumentType = require('../../extension-support/argument-type');
const BlockType = require('../../extension-support/block-type');
const Cast = require('../../util/cast');
const formatMessage = require('format-message');
const {getSerialBus} = require('../sejonglab_arduino/serial-bus');

/*
 * SejongLab Wi-Fi / HTTP extension.
 *
 * Unlike the SejongLab API extension (which fetches from the browser),
 * these blocks run on the board itself: the connected ESP32-family
 * board (basic ESP32, ESP32-S3, UNIHIKER K10, XIAO ESP32S3 Sense)
 * joins Wi-Fi and makes HTTP requests, so downloaded programs keep
 * working without the browser. Commands use the shared NET_ protocol
 * implemented by both ESP32 firmwares; SSID/password and parameter
 * key/value pairs are tab-separated because they may contain ':'.
 * All block labels are Korean.
 */
const clean = value => Cast.toString(value)
    .replace(/[\r\n\t]/g, ' ')
    .trim();
const clamp = (value, min, max) =>
    Math.max(min, Math.min(max, Math.round(Cast.toNumber(value))));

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
const strArg = defaultValue => ({type: ArgumentType.STRING, defaultValue});
const numArg = defaultValue => ({type: ArgumentType.NUMBER, defaultValue});
const menuArg = (menu, defaultValue) => ({type: ArgumentType.STRING, menu, defaultValue});

// The board escapes backslashes and line breaks in HTTP bodies so the
// whole response fits one protocol line; restore the original text so
// the JSON extension can parse it.
const unescapeBody = text => Cast.toString(text)
    .replace(/\\n/g, '\n')
    .replace(/\\r/g, '\r')
    .replace(/\\\\/g, '\\');

class SejongLabWifiBlocks {
    constructor (runtime) {
        this.runtime = runtime;
        this.bus = getSerialBus();
    }

    getInfo () {
        return {
            id: 'sejongWifi',
            name: formatMessage({
                id: 'sejongWifi.categoryName',
                default: '세종랩 Wi-Fi',
                description: 'Label for the SejongLab Wi-Fi/HTTP extension category'
            }),
            color1: '#7048E8',
            color2: '#6741D9',
            color3: '#5F3DC4',
            subcategoryPrefix: '세종랩',
            subcategories: ['Wi-Fi', 'HTTP'],
            blocks: [
                cmd('wifiConnect',
                    'Wi-Fi 핫스팟 계정 [SSID] 비밀번호 [PASS]에 연결하기', {
                        SSID: strArg('yourSSID'),
                        PASS: strArg('yourPASSWD')
                    }),
                bool('wifiConnected', 'Wi-Fi 연결에 성공했습니까?'),
                cmd('wifiDisconnect', 'Wi-Fi 연결 끊기'),
                rep('wifiConfig', 'Wi-Fi 설정 [ITEM] 가져오기', {
                    ITEM: menuArg('configItems', 'IP')
                }),
                cmd('wifiAp',
                    'Wi-Fi 소프트 AP 모드 계정 [SSID] 비밀번호 [PASS]', {
                        SSID: strArg('yourSSID'),
                        PASS: strArg('yourPASSWD')
                    }),
                rep('wifiApIp', 'Wi-Fi 소프트 AP IP 가져오기'),
                rep('wifiDebug', 'Wi-Fi [ITEM] 가져오기', {
                    ITEM: menuArg('debugItems', 'DEBUG')
                }),
                '---',
                cmd('httpParam', 'HTTP 파라미터 키 [KEY] 값 [VALUE] 추가하기', {
                    KEY: strArg('key'),
                    VALUE: strArg('value')
                }),
                cmd('httpHeader', 'HTTP 요청 헤더 [TEXT] 추가하기', {
                    TEXT: strArg('Content-Type: application/json')
                }),
                cmd('httpRequest',
                    'HTTP [METHOD] URL [URL] 타임아웃 [TIMEOUT]ms 요청하기', {
                        METHOD: menuArg('methods', 'GET'),
                        URL: strArg('https://api.open-meteo.com/v1/forecast' +
                            '?latitude=37.45&longitude=126.7&current=temperature_2m'),
                        TIMEOUT: numArg(10000)
                    }),
                rep('httpStatus', 'HTTP 응답 상태 코드'),
                rep('httpRead', 'HTTP 응답 [MODE] 읽기', {
                    MODE: menuArg('readModes', 'ONE')
                })
            ],
            menus: {
                configItems: {
                    acceptReporters: false,
                    items: [
                        {text: 'IP 주소', value: 'IP'},
                        {text: 'SSID', value: 'SSID'},
                        {text: 'MAC 주소', value: 'MAC'},
                        {text: '신호 세기', value: 'RSSI'},
                        {text: '게이트웨이', value: 'GATEWAY'}
                    ]
                },
                debugItems: {
                    acceptReporters: false,
                    items: [
                        {text: '디버그 정보', value: 'DEBUG'},
                        {text: '오류 코드', value: 'ERROR'}
                    ]
                },
                methods: {
                    acceptReporters: false,
                    items: [
                        {text: 'GET', value: 'GET'},
                        {text: 'POST', value: 'POST'}
                    ]
                },
                readModes: {
                    acceptReporters: false,
                    items: [
                        {text: '한 줄', value: 'ONE'},
                        {text: '전체', value: 'ALL'}
                    ]
                }
            }
        };
    }

    // Send one command and wait for its exact OK/UNSUPPORTED reply.
    // Joining Wi-Fi and HTTP requests block on the board, so the stack
    // waits here until the board answers or the timeout passes.
    async _command (command, okLine, unsupportedLine, timeoutMs) {
        if (!this.bus.isConnected()) return null;
        const reply = this.bus.waitForLine([okLine, unsupportedLine], timeoutMs);
        await this.bus.send(command);
        return reply;
    }

    async wifiConnect (args) {
        await this._command(
            `NET_WIFI_CONNECT:${clean(args.SSID)}\t${clean(args.PASS)}`,
            'OK:NET_WIFI_CONNECT', 'UNSUPPORTED:NET_WIFI_CONNECT', 25000);
    }

    async wifiConnected () {
        const value = await this.bus.request(
            'NET_WIFI_CONNECTED', 'NET_WIFI_CONNECTED', 2000);
        return value > 0;
    }

    wifiDisconnect () {
        return this.bus.send('NET_WIFI_DISCONNECT');
    }

    wifiConfig (args) {
        const item = Cast.toString(args.ITEM);
        return this.bus.requestText(
            `NET_WIFI_CONFIG_${item}`, `NET_WIFI_CONFIG:${item}`, 2000);
    }

    async wifiAp (args) {
        await this._command(
            `NET_WIFI_AP:${clean(args.SSID)}\t${clean(args.PASS)}`,
            'OK:NET_WIFI_AP', 'UNSUPPORTED:NET_WIFI_AP', 10000);
    }

    wifiApIp () {
        return this.bus.requestText('NET_WIFI_AP_IP', 'NET_WIFI_AP_IP', 2000);
    }

    wifiDebug (args) {
        const item = Cast.toString(args.ITEM);
        return this.bus.requestText(
            `NET_WIFI_${item}`, `NET_WIFI_${item}`, 2000);
    }

    httpParam (args) {
        return this.bus.send(
            `NET_HTTP_PARAM:${clean(args.KEY)}\t${clean(args.VALUE)}`);
    }

    httpHeader (args) {
        return this.bus.send(
            `NET_HTTP_HEADER:${Cast.toString(args.TEXT)
                .replace(/[\r\n]/g, ' ')
                .trim()}`);
    }

    async httpRequest (args) {
        const method = Cast.toString(args.METHOD) === 'POST' ? 'POST' : 'GET';
        const timeout = clamp(args.TIMEOUT, 1000, 60000);
        const url = Cast.toString(args.URL)
            .replace(/[\r\n]/g, '')
            .trim();
        await this._command(
            `NET_HTTP_REQUEST:${method}:${timeout}:${url}`,
            'OK:NET_HTTP_REQUEST', 'UNSUPPORTED:NET_HTTP_REQUEST',
            timeout + 10000);
    }

    httpStatus () {
        return this.bus.request('NET_HTTP_STATUS', 'NET_HTTP_STATUS', 2000);
    }

    async httpRead (args) {
        const mode = Cast.toString(args.MODE) === 'ALL' ? 'ALL' : 'ONE';
        const text = await this.bus.requestText(
            `NET_HTTP_READ_${mode}`, `NET_HTTP_READ:${mode}`, 3000);
        return unescapeBody(text);
    }
}

module.exports = SejongLabWifiBlocks;
