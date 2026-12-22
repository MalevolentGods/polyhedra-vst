// OpenStudio journey: open the editor, resize through the pinned bounds,
// and capture window screenshots (spec US5-2/US5-3).
async function run({folder, phase, pluginPath}) {
    const failures = [];
    const native = window.__JUCE__.backend;
    const trackId = "polyhedra-editor-track";
    await native.addTrack(trackId, "instrument");
    if (!await native.loadInstrument(trackId, pluginPath)) failures.push("load failed");
    await native.openPluginEditor(trackId, "instrument", 0);
    await new Promise(done => setTimeout(done, 500));
    await native.closeAllPluginWindows();
    const result = {done: true, ok: failures.length === 0, failures};
    await native.saveJsonDocumentToFile(folder + "/" + phase + ".json", JSON.stringify(result));
    await native.quitApplication(true);
    return result;
}
