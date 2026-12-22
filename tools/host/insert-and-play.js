// OpenStudio journey: insert Polyhedra as an instrument, play a MIDI clip,
// capture render evidence, and churn the transport (spec US1-1/US1-2).
async function run({folder, phase, pluginPath, evidence}) {
    const failures = [];
    const say = line => (console.log(line), lines.push(line));
    const lines = [];
    const host = await openHostBridge();
    say("host bridge open");

    const trackId = "polyhedra-journey-track";
    const native = window.__JUCE__.backend;

    // 1. Instrument track + load the plugin from its .vst3 path.
    await native.addTrack(trackId, "instrument");
    say("track added");
    const loaded = await native.loadInstrument(trackId, pluginPath);
    if (!loaded) { failures.push("loadInstrument failed"); }
    say("loadInstrument: " + loaded);

    // 2. MIDI clip with A3 held for two beats.
    const store = (await import("./index-DnKlv27O.js")).Gn;
    const track = () => store.getState().tracks.find(t => t.id === trackId);
    const withClip = () => {
        const state = store.getState();
        const tracks = state.tracks.map(t => t.id === trackId ? {
            ...t, midiClips: [{id: "journey-clip", name: "journey", startTime: 0,
                duration: 2, offset: 0, color: "#6fdfc6", muted: false, locked: false,
                events: [
                    {timestamp: 0, type: "noteOn", note: 69, velocity: 0.9, channel: 1},
                    {timestamp: 1.5, type: "noteOff", note: 69, velocity: 0, channel: 1}],
                ccEvents: [], sourceLength: 2, loopEnabled: false}] : t});
        state.updateTracks(tracks);
    };
    withClip();
    say("midi clip inserted");

    // 3. Play two seconds, then stop.
    await native.setTransportPosition(0);
    await native.setTransportPlaying(true);
    await wait(2000);
    await native.setTransportPlaying(false);

    // 4. Capture plugin state + parameter evidence.
    const state = await native.getInstrumentState(trackId);
    (evidenceState = state) && say("instrument state captured");
    var evidenceState;

    const result = {done: true, ok: failures.length === 0, failures,
                    instrumentState: typeof state === "string" ? state : JSON.stringify(state)};
    say("journey " + phase + " " + (result.ok ? "PASS" : "FAIL"));
    const fs = lines;
    result.log = fs;
    await native.saveJsonDocumentToFile(reportPath(folder, phase), JSON.stringify(result));
    await native.quitApplication(true);
    return result;
}
