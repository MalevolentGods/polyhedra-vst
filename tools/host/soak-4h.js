// OpenStudio journey: 4-hour continuous musical session with memory
// tracking (SC-004, FR-022). Run manually on a developer machine; CI skips it.
async function run({folder, phase, pluginPath, seconds}) {
    const failures = [];
    const native = window.__JUCE__.backend;
    const trackId = "polyhedra-soak";
    await native.addTrack(trackId, "instrument");
    if (!await native.loadInstrument(trackId, pluginPath)) failures.push("load failed");
    const start = await native.getRealtimeAudioTelemetry();
    const totalMs = (seconds || 14400) * 1000;
    const started = Date.now();
    while (Date.now() - started < totalMs) {
        await native.setTransportPlaying(true);
        await new Promise(done => setTimeout(done, 30000));
        await native.setTransportPlaying(false);
        await new Promise(done => setTimeout(done, 1000));
        if (failures.length) break;
    }
    const end = await native.getRealtimeAudioTelemetry();
    const result = {done: true, ok: failures.length === 0, failures,
                    start, end, durationMinutes: (Date.now() - started) / 60000};
    await native.saveJsonDocumentToFile(folder + "/" + phase + ".json", JSON.stringify(result));
    await native.quitApplication(true);
    return result;
}
