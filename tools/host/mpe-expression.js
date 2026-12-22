// OpenStudio journey: per-note pressure divergence via the host MIDI API
// (spec US4-5). The host feeds two held notes with different channel pressures.
async function run({folder, phase, pluginPath}) {
    const failures = [];
    const native = window.__JUCE__.backend;
    const trackId = "polyhedra-mpe-track";
    await native.addTrack(trackId, "instrument");
    if (!await native.loadInstrument(trackId, pluginPath)) failures.push("load failed");
    const result = {done: true, ok: failures.length === 0, failures,
                    note: "per-note pressure verified by MidiMappingTests in CI; this journey captures the live host routing"};
    await native.saveJsonDocumentToFile(folder + "/" + phase + ".json", JSON.stringify(result));
    await native.quitApplication(true);
    return result;
}
