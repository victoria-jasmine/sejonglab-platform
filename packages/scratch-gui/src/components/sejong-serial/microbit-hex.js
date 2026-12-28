/**
 * Build a flashable micro:bit V2 .hex from a MicroPython main.py.
 *
 * The MICROBIT USB drive only accepts .hex files: copying a bare
 * main.py onto it does nothing, because a stock board has no
 * MicroPython filesystem to receive it. So the official MicroPython
 * V2 base hex (embedded as chunks, see firmware/embed-firmware.js)
 * is combined with the script through @microbit/microbit-fs, and the
 * student copies the resulting .hex to the MICROBIT drive.
 */
const buildMicrobitHex = async mainPy => {
    const manifestModule = await import('./firmware/microbit-hex.js');
    const {chunkCount} = manifestModule.default || manifestModule;
    const chunkModules = await Promise.all(
        Array.from({length: chunkCount}, (_, index) =>
            import(`./firmware/microbit-hex-${index + 1}.js`))
    );
    const baseHex = chunkModules.map(chunk => chunk.default || chunk).join('');
    const {MicropythonFsHex} = await import('@microbit/microbit-fs');
    const fsHex = new MicropythonFsHex(baseHex);
    fsHex.write('main.py', mainPy);
    return fsHex.getIntelHex();
};

export {buildMicrobitHex};
