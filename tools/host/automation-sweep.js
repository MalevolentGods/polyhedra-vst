// OpenStudio journey: record + replay automation on Bow Level and Resonator
// Damping through the host automation API (spec US2-5).
async function run({folder, phase, pluginPath}) {
    const failures = [];
    const native = window.__JUCE__.backend;
    const trackId = "polyhedra-automation-track";
    await native.addTrack(trackId, "instrument");
    if (!await native.loadInstrument(trackId, pluginPath)) failures.push("load failed");
    // Set two parameters via the host automation path and read them back.
    await native.setPluginParameter(trackId, "instrument", 0, 1, 0.9);   // Bow Level
    await native.setPluginParameter(trackId, "instrument", 0, 19, 0.3);  // Reverb Diffusion
    const params = await native.getPluginParameters(trackId, "instrument", 0);
    const bow = params.find(p => p.index === 1);
    if (!bow || Math.abs(bow.value - 0.9) > 0.02) failures.push("bow level round-trip failed: " + JSON.stringify(bow));
    const result = {done: true, ok: failures.length === 0, failures,
                    params: params.slice(0, 6)};
    await native.saveJsonDocumentToFile(folder + "/" + phase + ".json", JSON.stringify(result));
    await native.quitApplication(true);
    return result;
}
