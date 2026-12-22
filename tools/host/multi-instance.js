// OpenStudio journey: eight 4-voice instances + CPU meter capture (SC-009).
async function run({folder, phase, pluginPath}) {
    const failures = [];
    const native = window.__JUCE__.backend;
    for (let i = 0; i < 8; ++i) {
        const trackId = "polyhedra-multi-" + i;
        await native.addTrack(trackId, "instrument");
        if (!await native.loadInstrument(trackId, pluginPath)) failures.push("load " + i + " failed");
    }
    const telemetry = await native.getRealtimeAudioTelemetry();
    const result = {done: true, ok: failures.length === 0, failures,
                    telemetry, budget: "under 5% of one core per instance"};
    await native.saveJsonDocumentToFile(folder + "/" + phase + ".json", JSON.stringify(result));
    await native.quitApplication(true);
    return result;
}
