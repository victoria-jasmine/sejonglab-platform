/**
 * Minimal STK500v1 flasher for Arduino Uno (Optiboot) over Web Serial.
 *
 * The port must already be open at 115200 baud and not in use by the
 * serial bus read loop. `flashUnoFirmware` toggles DTR/RTS to reset the
 * board into its bootloader, syncs, writes the firmware image page by
 * page (128-byte pages), verifies each page by reading it back, and
 * leaves programming mode so the new firmware starts.
 */

const INSYNC = 0x14;
const OK = 0x10;
const CRC_EOP = 0x20;
const GET_SYNC = 0x30;
const ENTER_PROGMODE = 0x50;
const LEAVE_PROGMODE = 0x51;
const LOAD_ADDRESS = 0x55;
const PROG_PAGE = 0x64;
const READ_PAGE = 0x74;
const MEMTYPE_FLASH = 0x46; // 'F'
const PAGE_SIZE = 128;

const sleep = ms => new Promise(resolve => setTimeout(resolve, ms));

/**
 * Buffered byte reader over a Web Serial readable stream.
 * Lets the flasher await exact byte counts with a timeout instead of
 * dealing with arbitrary chunk boundaries.
 */
class ByteReader {
    constructor (port) {
        this.reader = port.readable.getReader();
        this.buffer = [];
        this.waiters = [];
        this.closed = false;
        this.pump();
    }

    async pump () {
        try {
            for (;;) {
                const {value, done} = await this.reader.read();
                if (done) break;
                if (value) {
                    for (const byte of value) this.buffer.push(byte);
                    this.notify();
                }
            }
        } catch {
            // Port closed or unplugged; pending reads time out / reject.
        }
        this.closed = true;
        this.notify();
    }

    notify () {
        const waiters = this.waiters;
        this.waiters = [];
        waiters.forEach(resolve => resolve());
    }

    async read (count, timeoutMs) {
        const deadline = Date.now() + timeoutMs;
        while (this.buffer.length < count) {
            if (this.closed) throw new Error('포트가 닫혔습니다. 보드 연결을 확인해 주세요.');
            const remaining = deadline - Date.now();
            if (remaining <= 0) throw new Error('보드 응답이 없습니다. 보드 종류와 포트를 확인해 주세요.');
            await Promise.race([
                new Promise(resolve => this.waiters.push(resolve)),
                sleep(remaining)
            ]);
        }
        return this.buffer.splice(0, count);
    }

    /** Drop any bytes received so far (bootloader noise, old firmware output). */
    flush () {
        this.buffer = [];
    }

    async release () {
        try {
            await this.reader.cancel();
        } catch {
            // Already closed.
        }
        try {
            this.reader.releaseLock();
        } catch {
            // Already released.
        }
    }
}

class Stk500 {
    constructor (port) {
        this.port = port;
        this.reader = new ByteReader(port);
    }

    async write (bytes) {
        const writer = this.port.writable.getWriter();
        try {
            await writer.write(new Uint8Array(bytes));
        } finally {
            writer.releaseLock();
        }
    }

    /**
     * Send a command and expect the INSYNC/OK reply (with optional payload).
     * @param {number[]} bytes - command bytes without the CRC_EOP terminator
     * @param {number} [payloadLength] - payload bytes expected between INSYNC and OK
     * @param {number} [timeoutMs] - reply timeout
     * @returns {Promise<number[]>} the payload bytes
     */
    async command (bytes, payloadLength = 0, timeoutMs = 1000) {
        await this.write([...bytes, CRC_EOP]);
        const reply = await this.reader.read(payloadLength + 2, timeoutMs);
        if (reply[0] !== INSYNC || reply[reply.length - 1] !== OK) {
            throw new Error('보드 부트로더 응답이 올바르지 않습니다.');
        }
        return reply.slice(1, 1 + payloadLength);
    }

    /** Toggle DTR/RTS the way avrdude's arduino programmer does. */
    async resetBoard () {
        if (this.port.setSignals) {
            await this.port.setSignals({dataTerminalReady: false, requestToSend: false});
            await sleep(100);
            await this.port.setSignals({dataTerminalReady: true, requestToSend: true});
        }
        await sleep(50);
        this.reader.flush();
    }

    async sync () {
        // Optiboot only listens briefly after reset, so retry the sync
        // a few times and re-reset once if it never answers.
        for (let attempt = 0; attempt < 12; attempt++) {
            try {
                await this.command([GET_SYNC], 0, 250);
                return;
            } catch {
                if (attempt === 5) await this.resetBoard();
                this.reader.flush();
            }
        }
        throw new Error('보드를 찾지 못했습니다. 아두이노 우노인지, 포트가 맞는지 확인해 주세요.');
    }

    async flash (image, onProgress) {
        await this.resetBoard();
        await this.sync();
        await this.command([ENTER_PROGMODE]);
        const pageCount = Math.ceil(image.length / PAGE_SIZE);
        for (let page = 0; page < pageCount; page++) {
            const offset = page * PAGE_SIZE;
            const chunk = image.slice(offset, offset + PAGE_SIZE);
            const padded = new Uint8Array(PAGE_SIZE).fill(0xff);
            padded.set(chunk);
            const wordAddress = offset / 2;
            await this.command([LOAD_ADDRESS, wordAddress & 0xff, (wordAddress >> 8) & 0xff]);
            await this.command(
                [PROG_PAGE, (PAGE_SIZE >> 8) & 0xff, PAGE_SIZE & 0xff, MEMTYPE_FLASH, ...padded],
                0,
                2000
            );
            // Verify: read the page back and compare.
            await this.command([LOAD_ADDRESS, wordAddress & 0xff, (wordAddress >> 8) & 0xff]);
            const readBack = await this.command(
                [READ_PAGE, (PAGE_SIZE >> 8) & 0xff, PAGE_SIZE & 0xff, MEMTYPE_FLASH],
                PAGE_SIZE,
                2000
            );
            for (let i = 0; i < PAGE_SIZE; i++) {
                if (readBack[i] !== padded[i]) {
                    throw new Error(`펌웨어 검증에 실패했습니다 (${page + 1}/${pageCount} 페이지). 다시 시도해 주세요.`);
                }
            }
            if (onProgress) onProgress(page + 1, pageCount);
        }
        await this.command([LEAVE_PROGMODE]);
    }

    async close () {
        await this.reader.release();
    }
}

/**
 * Flash a raw firmware image to an Arduino Uno on an open Web Serial port.
 * @param {SerialPort} port - open port at 115200 baud, not used elsewhere
 * @param {Uint8Array} image - raw .bin contents (not Intel HEX)
 * @param {function(number, number): void} [onProgress] - called with (pagesDone, pagesTotal)
 */
const flashUnoFirmware = async (port, image, onProgress) => {
    const stk = new Stk500(port);
    try {
        await stk.flash(image, onProgress);
    } finally {
        await stk.close();
    }
};

/**
 * Parse an Intel HEX text (as produced by arduino-cli) into a raw image.
 * Only data records (type 00) and extended linear address (type 04) are
 * needed for Uno firmware; checksums are verified.
 * @param {string} hexText - Intel HEX file contents
 * @returns {Uint8Array} raw firmware image starting at address 0
 */
const parseIntelHex = hexText => {
    const chunks = [];
    let baseAddress = 0;
    let maxAddress = 0;
    for (const rawLine of hexText.split('\n')) {
        const line = rawLine.trim();
        if (!line) continue;
        if (line[0] !== ':') throw new Error('펌웨어 파일 형식이 올바르지 않습니다.');
        const bytes = [];
        for (let i = 1; i + 1 < line.length; i += 2) {
            bytes.push(parseInt(line.slice(i, i + 2), 16));
        }
        const count = bytes[0];
        const address = (bytes[1] << 8) | bytes[2];
        const type = bytes[3];
        const data = bytes.slice(4, 4 + count);
        const checksum = bytes.reduce((sum, byte) => (sum + byte) & 0xff, 0);
        if (checksum !== 0) throw new Error('펌웨어 파일이 손상되었습니다.');
        if (type === 0x00) {
            chunks.push({address: baseAddress + address, data});
            maxAddress = Math.max(maxAddress, baseAddress + address + count);
        } else if (type === 0x04) {
            baseAddress = ((data[0] << 8) | data[1]) << 16;
        }
    }
    const image = new Uint8Array(maxAddress).fill(0xff);
    for (const chunk of chunks) image.set(chunk.data, chunk.address);
    return image;
};

module.exports = {flashUnoFirmware, parseIntelHex, Stk500, PAGE_SIZE};
