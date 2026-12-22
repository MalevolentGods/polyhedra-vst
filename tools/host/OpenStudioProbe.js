// Shared host-API helpers for Polyhedra journeys (family pattern: the CUMULUS
// OpenStudioProbe bridge). Runs inside a disposable OpenStudio profile copy.
async function wait(ms) { return new Promise(done => setTimeout(done, ms)); }

async function openHostBridge() {
    await wait(3500);  // let the webui and audio device settle
    const host = window.__JUCE__ && window.__JUCE__.backend;
    if (!host) throw Error("OpenStudio host bridge unavailable");
    return host;
}

function reportPath(folder, phase) { return folder + "/" + phase + ".json"; }
