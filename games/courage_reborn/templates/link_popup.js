const MOD_ID = @mod@;
const SETTLE = 100;
const native = globalThis.__cr_native;

const dispatch = (message) => native.dispatch(JSON.stringify(message));
const tell = (action, data) => dispatch({type: "modui/emit", modId: MOD_ID, action, data});
const ask = (name) => new Promise((resolve, reject) => native.query(name, "{}", resolve, reject));

async function tellValues() {
  tell("text", {kind: "settingValues", text: await ask("settings/values")});
}

async function tellSettings() {
  tell("text", {kind: "settings", text: await ask("settings/schema")});
  await tellValues();
}

function listen() {
  if (globalThis.__stagekit_listening) return;
  globalThis.__stagekit_listening = true;
  let timer = null;
  native.subscribe((text) => {
    if (JSON.parse(text).type !== "setting/changed") return;
    clearTimeout(timer);
    timer = setTimeout(tellValues, SETTLE);
  });
}

const work = {
  textures: () => dispatch({type: "texturepacks/rescan"}),
  settings: tellSettings,
  setting: async ({id, value}) => {
    dispatch({type: "setting/set", id, value});
    await tellValues();
  },
};

function LinkPopup({state: {jobs = []}}) {
  const last = React.useRef(0);
  React.useEffect(() => {
    listen();
    const next = jobs.filter(({number}) => number > last.current);
    if (next.length === 0) return;
    last.current = next[next.length - 1].number;
    Promise.all(next.map((job) => work[job.what](job)))
      .catch((error) => tell("problem", {text: String(error)}))
      .then(() => tell("done", {number: last.current}));
  }, [jobs]);
  return null;
}

__cr_mod_register_popup(MOD_ID, {Panel: LinkPopup});
