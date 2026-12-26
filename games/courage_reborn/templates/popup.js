const {classNames: css, colors} = globalThis.__CR_MOD_UI__;
const h = React.createElement;

const LifeBar = ({title, share, strain}) =>
  h(
    "box",
    {style: {position: "absolute", left: 0, right: 0, bottom: 64, alignItems: "center", pointerEvents: "none"}},
    h("text", {className: css.title, style: {fontSize: 22, marginBottom: 6}}, title),
    h(
      "box",
      {style: {width: 560, height: 16, padding: 2, borderWidth: 2, borderStyle: "solid", borderColor: colors.gold, borderRadius: 3, backgroundColor: "#0c0a08d0"}},
      h("box", {style: {width: `${Math.round(share * 100)}%`, height: "100%", borderRadius: 1, backgroundColor: "#a3271c"}}),
    ),
    h("box", {style: {width: `${Math.round(strain * 440)}px`, height: 5, marginTop: 5, borderRadius: 2, backgroundColor: strain > 0.65 ? "#f0a63a" : colors.gold}}),
  );

const Key = ({button, color, text}) =>
  h(
    "box",
    {style: {flexDirection: "row", alignItems: "center", marginLeft: 22}},
    h(
      "box",
      {style: {width: 26, height: 26, marginRight: 8, borderRadius: 13, alignItems: "center", justifyContent: "center", backgroundColor: color}},
      h("text", {style: {fontSize: 15, color: "#ffffff"}}, button),
    ),
    h("text", {className: css.body, style: {fontSize: 18}}, text),
  );

const Question = ({text, who, asks}) =>
  h(
    "box",
    {style: {position: "absolute", left: 0, right: 0, bottom: 70, alignItems: "center", pointerEvents: "none"}},
    h(
      "box",
      {style: {width: 760, padding: 24, borderWidth: 1, borderStyle: "solid", borderColor: colors.gold, borderRadius: 10, backgroundColor: "#0c0a08f2"}},
      who && h("text", {className: css.accent, style: {fontSize: 18, marginBottom: 8}}, who),
      h("text", {className: css.body, style: {fontSize: 24, lineHeight: 1.35}}, text),
      h(
        "box",
        {style: {flexDirection: "row", justifyContent: "flex-end", marginTop: 14}},
        h(Key, {button: "A", color: "#2f8f4e", text: asks ? "Yes" : "Go on"}),
        asks && h(Key, {button: "B", color: "#b3392f", text: "No"}),
      ),
    ),
  );

const Popup = ({state: {lifeBar, question}}) =>
  h(
    "box",
    {style: {position: "absolute", left: 0, top: 0, width: "100%", height: "100%", pointerEvents: "none"}},
    lifeBar && h(LifeBar, lifeBar),
    question && h(Question, question),
  );

__cr_mod_register_popup(@mod@, {Panel: Popup});
