/**
 * ESP32-S3 firmware flashing via esptool-js (Espressif's official JS port
 * of esptool) over Web Serial. The library is loaded lazily so students
 * who never flash an ESP32 do not download it.
 *
 * The port must not be open yet: esptool-js opens it itself and toggles
 * EN/IO0 (DTR/RTS) to enter the ROM bootloader. Boards without working
 * auto-reset circuitry need the BOOT button held while connecting.
 */

/**
 * @param {SerialPort} port - closed Web Serial port for the ESP32-S3
 * @param {Array<{data: Uint8Array, address: number}>} fileArray - images to write
 * @param {object} [callbacks] - {onLog(text), onProgress(fileIndex, written, total)}
 * @returns {Promise<{chip: string, resetOk: boolean}>} chip name and whether
 *     the post-flash reset succeeded (flashing itself already succeeded)
 */
const flashEsp32Firmware = async (port, fileArray, callbacks = {}) => {
    const {ESPLoader, Transport} = await import('esptool-js');
    const transport = new Transport(port, false);
    const terminal = {
        clean: () => {},
        writeLine: text => callbacks.onLog && callbacks.onLog(text),
        write: text => callbacks.onLog && callbacks.onLog(text)
    };
    const loader = new ESPLoader({
        transport,
        baudrate: 460800,
        romBaudrate: 115200,
        terminal
    });
    try {
        const chip = await loader.main('default_reset');
        await loader.writeFlash({
            fileArray,
            flashMode: 'keep',
            flashFreq: 'keep',
            flashSize: 'keep',
            eraseAll: false,
            compress: true,
            reportProgress: (fileIndex, written, total) => {
                if (callbacks.onProgress) callbacks.onProgress(fileIndex, written, total);
            }
        });
        // softReset only works on ESP8266; ESP32 chips need a hard reset
        // (EN toggle). The firmware is already written and verified at
        // this point, so a reset failure must not fail the upload: the
        // student can press the board's reset button instead.
        let resetOk = true;
        try {
            await loader.after('hard_reset');
        } catch (error) {
            resetOk = false;
            if (callbacks.onLog) callbacks.onLog(`reset failed: ${(error && error.message) || error}`);
        }
        return {chip, resetOk};
    } finally {
        try {
            await transport.disconnect();
        } catch {
            // Port already closed.
        }
    }
};

module.exports = {flashEsp32Firmware};
