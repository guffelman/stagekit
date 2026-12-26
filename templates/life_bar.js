const {classNames: css, colors} = globalThis.__CR_MOD_UI__;
const h = React.createElement;

const LifeBar = ({state: {lifeBar}}) => {
  if (!lifeBar) return null;
  const {title, share, strain} = lifeBar;
  return h(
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
};

__cr_mod_register_popup(@mod@, {Panel: LifeBar});
