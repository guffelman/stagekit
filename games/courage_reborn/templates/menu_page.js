const MOD_ID = @mod@;
const {classNames: css, colors, input} = globalThis.__CR_MOD_UI__;
const h = React.createElement;

const SIZES = {title: 20, label: 16, help: 13};
const SHOWN = {
  switch: (value) => (value ? "On" : "Off"),
  choice: (value) => value,
  number: (value) => String(value),
};

const turned = {
  switch: (piece, value) => !value,
  choice: ({choices}, value, by) => choices[(choices.indexOf(value) + by + choices.length) % choices.length],
  number: ({least, most, step}, value, by) => Math.min(most, Math.max(least, Number((value + by * step).toFixed(4)))),
};

const words = (className, fontSize, text, {key, ...style} = {}) => h("text", {key, className, style: {fontSize, ...style}}, text);

function Arrow({text, onPress}) {
  return h("box", {className: css.btn, style: {height: 34, alignSelf: "center"}, onClick: onPress}, words(css.btnLabel, SIZES.label, text));
}

function Setting({piece, value, turn}) {
  return h(
    "box",
    {className: css.row, style: {flexShrink: 0}},
    h(Arrow, {text: "<", onPress: () => turn(-1)}),
    words(css.body, SIZES.label, SHOWN[piece.kind](value), {width: 150, textAlign: "center"}),
    h(Arrow, {text: ">", onPress: () => turn(1)}),
  );
}

function Line({piece, value, isOn, onHover, turn, press}) {
  const isButton = piece.kind === "button";
  return h(
    "box",
    {
      className: css.row,
      style: {
        flexWrap: "nowrap",
        justifyContent: "space-between",
        padding: 10,
        marginBottom: 6,
        borderWidth: 1,
        borderStyle: "solid",
        borderRadius: 4,
        borderColor: isOn ? colors.gold : "transparent",
        backgroundColor: isOn ? colors.panel : "transparent",
        pointerEvents: "auto",
      },
      onMouseEnter: onHover,
      onClick: isButton ? press : undefined,
    },
    h(
      "box",
      {className: css.col, style: {flexShrink: 1}},
      words(isButton ? css.accent : css.body, SIZES.label, piece.text),
      piece.help && words(css.muted, SIZES.help, piece.help, {marginTop: 3}),
    ),
    !isButton && h(Setting, {piece, value, turn}),
  );
}

function Missions({title, missions}) {
  return h(
    "box",
    {className: css.col, style: {marginBottom: 8}},
    words(css.title, SIZES.title, title, {marginTop: 14, marginBottom: 8}),
    missions.length === 0 && words(css.muted, SIZES.label, "None yet"),
    missions.map(({name, text, done}, index) =>
      h(
        "box",
        {key: index, className: css.col, style: {padding: 10}},
        words(done ? css.muted : css.accent, SIZES.label, name),
        words(css.muted, SIZES.help, text, {marginTop: 3}),
      ),
    ),
  );
}

const STILL = ["heading", "text", "missions"];

function Panel({state: {pieces = [], values = {}, missions = []}, emit}) {
  const [picked, setPicked] = React.useState(0);
  const lines = pieces.flatMap(({kind}, index) => (STILL.includes(kind) ? [] : [index]));
  const press = (index) => emit("press", {number: index + 1});
  const turn = (index, by) => {
    const piece = pieces[index];
    emit("change", {key: piece.key, value: turned[piece.kind](piece, values[piece.key], by)});
  };
  const change = (by) => {
    const index = lines[picked];
    if (index === undefined) return;
    if (pieces[index].kind !== "button") turn(index, by || 1);
    else if (by === 0) press(index);
  };
  const move = (by) => {
    const next = Math.max(0, Math.min(lines.length - 1, picked + by));
    setPicked(next);
    input.reveal?.(next / Math.max(1, lines.length - 1));
  };
  const keys = {
    up: () => move(-1),
    down: () => move(1),
    left: () => change(-1),
    right: () => change(1),
    confirm: () => change(0),
  };
  React.useEffect(() => {
    input.handler = (key) => keys[key]?.();
    return () => {
      input.handler = null;
    };
  });
  return h(
    "box",
    {className: css.col, style: {padding: 16}},
    pieces.map((piece, index) => {
      if (piece.kind === "heading") return words(css.title, SIZES.title, piece.text, {key: index, marginTop: 14, marginBottom: 8});
      if (piece.kind === "text") return words(css.muted, SIZES.label, piece.text, {key: index, marginBottom: 8});
      if (piece.kind === "missions") return h(Missions, {key: index, title: piece.text, missions});
      return h(Line, {
        key: index,
        piece,
        value: values[piece.key],
        isOn: lines[picked] === index,
        onHover: () => setPicked(lines.indexOf(index)),
        turn: (by) => turn(index, by),
        press: () => press(index),
      });
    }),
  );
}

globalThis.__cr_mod_register(MOD_ID, {Panel, title: @title@});
