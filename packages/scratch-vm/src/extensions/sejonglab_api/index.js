const ArgumentType = require('../../extension-support/argument-type');
const BlockType = require('../../extension-support/block-type');
const Cast = require('../../util/cast');
const formatMessage = require('format-message');

/**
 * SejongLab API extension. Fetches external API data from the browser so
 * blocks can combine it with the SejongLab JSON extension and device
 * blocks (for example, showing the weather on an OLED).
 *
 * Weather uses Open-Meteo (https://open-meteo.com), which needs no API
 * key and allows cross-origin requests. Other APIs only work when the
 * server allows CORS; otherwise the browser blocks the request and the
 * block returns an empty value with the reason in the last-error block.
 * All block labels are Korean.
 */
const REQUEST_TIMEOUT_MS = 10000;
const WEATHER_CACHE_MS = 5 * 60 * 1000;
const GEOCODING_URL = 'https://geocoding-api.open-meteo.com/v1/search';
const FORECAST_URL = 'https://api.open-meteo.com/v1/forecast';

// WMO weather codes returned by Open-Meteo, as Korean labels.
const WEATHER_LABELS = {
    0: '맑음',
    1: '대체로 맑음',
    2: '부분적으로 흐림',
    3: '흐림',
    45: '안개',
    48: '안개',
    51: '이슬비',
    53: '이슬비',
    55: '이슬비',
    56: '어는 이슬비',
    57: '어는 이슬비',
    61: '약한 비',
    63: '비',
    65: '강한 비',
    66: '어는 비',
    67: '어는 비',
    71: '약한 눈',
    73: '눈',
    75: '강한 눈',
    77: '싸락눈',
    80: '약한 소나기',
    81: '소나기',
    82: '강한 소나기',
    85: '눈 소나기',
    86: '눈 소나기',
    95: '천둥번개',
    96: '우박을 동반한 천둥번개',
    99: '우박을 동반한 천둥번개'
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
const strArg = defaultValue => ({type: ArgumentType.STRING, defaultValue});

class SejongLabApiBlocks {
    constructor () {
        this._lastError = '';
        this._lastOk = false;
        this._weatherCache = new Map();
    }

    getInfo () {
        return {
            id: 'sejongApi',
            name: formatMessage({
                id: 'sejongApi.categoryName',
                default: '세종랩 API',
                description: 'Label for the SejongLab API extension category'
            }),
            color1: '#1971C2',
            color2: '#1864AB',
            color3: '#14558F',
            subcategoryPrefix: 'API',
            subcategories: ['데이터 가져오기', '날씨', '상태'],
            blocks: [
                rep('fetchUrl', '[URL]에서 데이터 가져오기', {
                    URL: strArg('https://api.open-meteo.com/v1/forecast?latitude=37.45&longitude=126.7' +
                        '&current=temperature_2m,weather_code')
                }),
                '---',
                rep('weatherJson', '[CITY] 날씨 데이터 가져오기', {
                    CITY: strArg('인천')
                }),
                rep('weatherTemp', '[CITY] 현재 기온(°C)', {
                    CITY: strArg('인천')
                }),
                rep('weatherCondition', '[CITY] 현재 날씨', {
                    CITY: strArg('인천')
                }),
                rep('weatherHumidity', '[CITY] 현재 습도(%)', {
                    CITY: strArg('인천')
                }),
                '---',
                bool('lastRequestOk', '마지막 API 요청 성공했습니까?'),
                rep('lastError', '마지막 API 오류')
            ]
        };
    }

    /**
     * GET a URL as text with a timeout. Returns '' and records the
     * reason in _lastError when the request fails for any reason,
     * including the browser blocking it over CORS.
     * @param {string} url - address to fetch
     * @returns {Promise<string>} response text, or '' on failure
     */
    async _fetchText (url) {
        const address = Cast.toString(url).trim();
        if (!/^https?:\/\//i.test(address)) {
            this._lastOk = false;
            this._lastError = '주소는 http:// 또는 https://로 시작해야 합니다.';
            return '';
        }
        let timer = null;
        try {
            const options = {method: 'GET'};
            if (typeof AbortController !== 'undefined') {
                const controller = new AbortController();
                options.signal = controller.signal;
                timer = setTimeout(() => controller.abort(), REQUEST_TIMEOUT_MS);
            }
            const response = await fetch(address, options);
            if (!response.ok) {
                this._lastOk = false;
                this._lastError = `서버가 오류를 돌려줬습니다. (상태 코드 ${response.status})`;
                return '';
            }
            const text = await response.text();
            this._lastOk = true;
            this._lastError = '';
            return text;
        } catch (error) {
            this._lastOk = false;
            this._lastError = error && error.name === 'AbortError' ?
                '요청 시간이 초과됐습니다. 인터넷 연결을 확인해 주세요.' :
                '데이터를 가져오지 못했습니다. 주소가 맞는지, 그 API가 브라우저 접근(CORS)을 허용하는지 확인해 주세요.';
            return '';
        } finally {
            if (timer !== null) clearTimeout(timer);
        }
    }

    fetchUrl (args) {
        return this._fetchText(args.URL);
    }

    /**
     * Current weather for a city name via Open-Meteo geocoding plus
     * forecast. Cached briefly so the temperature, condition and
     * humidity blocks in one stack share a single request.
     * @param {string} city - city name, Korean or English
     * @returns {Promise<object|null>} parsed forecast JSON, or null
     */
    async _weather (city) {
        const name = Cast.toString(city).trim();
        if (name === '') {
            this._lastOk = false;
            this._lastError = '도시 이름을 입력해 주세요.';
            return null;
        }
        const cached = this._weatherCache.get(name);
        if (cached && Date.now() - cached.at < WEATHER_CACHE_MS) {
            return cached.data;
        }
        const geoText = await this._fetchText(
            `${GEOCODING_URL}?name=${encodeURIComponent(name)}&count=1&language=ko&format=json`);
        if (geoText === '') return null;
        let place = null;
        try {
            const geo = JSON.parse(geoText);
            place = geo.results && geo.results[0];
        } catch {
            place = null;
        }
        if (!place) {
            this._lastOk = false;
            this._lastError = `'${name}' 도시를 찾지 못했습니다. 도시 이름을 확인해 주세요.`;
            return null;
        }
        const forecastText = await this._fetchText(
            `${FORECAST_URL}?latitude=${place.latitude}&longitude=${place.longitude}` +
            '&current=temperature_2m,relative_humidity_2m,weather_code&timezone=auto');
        if (forecastText === '') return null;
        let data = null;
        try {
            data = JSON.parse(forecastText);
        } catch {
            data = null;
        }
        if (!data || !data.current) {
            this._lastOk = false;
            this._lastError = '날씨 데이터를 읽지 못했습니다.';
            return null;
        }
        data.city = place.name;
        this._weatherCache.set(name, {at: Date.now(), data});
        return data;
    }

    async weatherJson (args) {
        const data = await this._weather(args.CITY);
        return data ? JSON.stringify(data) : '';
    }

    async weatherTemp (args) {
        const data = await this._weather(args.CITY);
        return data ? Cast.toNumber(data.current.temperature_2m) : 0;
    }

    async weatherCondition (args) {
        const data = await this._weather(args.CITY);
        if (!data) return '';
        return WEATHER_LABELS[data.current.weather_code] || '알 수 없음';
    }

    async weatherHumidity (args) {
        const data = await this._weather(args.CITY);
        return data ? Cast.toNumber(data.current.relative_humidity_2m) : 0;
    }

    lastRequestOk () {
        return this._lastOk;
    }

    lastError () {
        return this._lastError;
    }
}

module.exports = SejongLabApiBlocks;
