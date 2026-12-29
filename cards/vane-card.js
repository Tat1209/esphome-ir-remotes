// エアコンの風向を、向きの絵で選ぶカード(ダッシュボード用)。
//
// 入れ方: このファイルを Home Assistant の config/www/ に置き、設定 → ダッシュボード → リソース で
// /local/vane-card.js を「JavaScript モジュール」として足す。
//
// 使い方:
//   - type: custom:vane-card
//     entity: select.xxx           風向。選択肢の順にボタンを並べる
//     name: 風向
//     color: cyan                  選んでいるボタンの色(HA の色の名前)
//     angles: { 水平: 0, 真下: 90 }  選択肢の向き(度。0 が水平、90 が真下)
//     swing: 首振り                 首振りの選択肢。angles にも swing にもない選択肢は、文字で出す
//
// 更新したら、リソースの URL を /local/vane-card.js?v=2 のように変える(端末に残った古い版を使わせない)。

// 壁のエアコンを横から見た絵。本体の右下の吹き出し口から風が出る
const OUTLET = { x: 10, y: 11 };
const point = (angle, length) => {
  const radian = (angle * Math.PI) / 180;
  return `${(OUTLET.x + length * Math.cos(radian)).toFixed(1)} ${(OUTLET.y + length * Math.sin(radian)).toFixed(1)}`;
};
const arrow = (angle, length) =>
  `M${point(angle, 4)}L${point(angle, length)}M${point(angle - 18, length - 5)}L${point(angle, length)}L${point(angle + 18, length - 5)}`;
const picture = (wind) =>
  `<svg width="30" height="30" viewBox="0 0 30 30"><rect x="1" y="2" width="11" height="7" rx="2" fill="currentColor" stroke="none" opacity=".5"/>${wind}</svg>`;
const angleIcon = (angle) => picture(`<path d="${arrow(angle, 17)}"/>`);
// 弧の両矢印の片方の先。direction は弧に沿った向き(-1 が水平側、1 が真下側)
const arcTip = (angle, direction) => {
  const [x, y] = point(angle, 14).split(" ").map(Number);
  const barb = (spread) => {
    const radian = ((angle - 90 * direction + spread) * Math.PI) / 180;
    return `${(x + 4.5 * Math.cos(radian)).toFixed(1)} ${(y + 4.5 * Math.sin(radian)).toFixed(1)}`;
  };
  return `M${barb(38)}L${x} ${y}L${barb(-38)}`;
};
const swingIcon = picture(
  `<path class="arc" d="M${point(2, 14)}A14 14 0 0 1 ${point(88, 14)}${arcTip(2, -1)}${arcTip(88, 1)}"/>
   <path class="sweep" d="${arrow(0, 17)}"/>`
);

const STYLE = `
  :host { display: block; height: 100%; }
  ha-card { display: flex; flex-direction: column; justify-content: space-between; box-sizing: border-box; height: 100%; min-height: 120px;
            padding: 10px; }
  .header { display: flex; align-items: center; gap: 10px; }
  .icon { display: grid; place-items: center; width: 36px; height: 36px; border-radius: 50%;
          color: var(--accent); background: color-mix(in srgb, currentColor 20%, transparent); }
  .name { font-size: 14px; font-weight: 500; line-height: 1.35; }
  .state { font-size: 12px; line-height: 1.35; }
  .buttons { display: flex; gap: 4px; padding: 4px; border-radius: 12px;
             background: color-mix(in srgb, var(--disabled-color, #bdbdbd) 20%, transparent); }
  button { flex: 1; min-width: 0; height: 40px; padding: 0; border: 0; border-radius: 8px; background: none; color: var(--primary-text-color);
           font: 500 12px/1 inherit; font-family: inherit; cursor: pointer; -webkit-tap-highlight-color: transparent; }
  button.selected { background: var(--accent); color: #fff; }
  svg { display: block; margin: auto; fill: none; stroke: currentColor; stroke-width: 2; stroke-linecap: round; stroke-linejoin: round; }
  /* 首振り: ふだんは弧の両矢印、選んでいる間は矢印が実際に振れる */
  .sweep { display: none; transform-origin: ${OUTLET.x}px ${OUTLET.y}px; animation: sweep 2.5s ease-in-out infinite alternate; }
  .selected .sweep { display: inline; }
  .selected .arc { display: none; }
  @keyframes sweep { to { transform: rotate(90deg); } }
  @media (prefers-reduced-motion: reduce) { .sweep { animation: none; transform: rotate(45deg); } }
`;

class VaneCard extends HTMLElement {
  setConfig(config) {
    if (!config.entity) throw new Error("entity を指定してください");
    this._config = { angles: {}, ...config };
    this.style.setProperty("--accent", `var(--${config.color ?? "primary"}-color)`);
  }

  getCardSize() { return 2; }
  getGridOptions() { return { columns: "full", rows: 2, min_columns: 6 }; }

  set hass(hass) {
    this._hass = hass;
    const entity = hass.states[this._config.entity];
    if (!entity || entity === this._entity) return;
    this._entity = entity;
    if (!this.shadowRoot) this._build();
    this._state.textContent = entity.state;
    for (const button of this._buttons) button.classList.toggle("selected", button.title === entity.state);
  }

  _build() {
    const { name, angles, swing, entity } = this._config;
    this.attachShadow({ mode: "open" }).innerHTML = `<style>${STYLE}</style>
      <ha-card>
        <div class="header">
          <span class="icon"><ha-icon icon="mdi:arrow-oscillating"></ha-icon></span>
          <div><div class="name"></div><div class="state"></div></div>
        </div>
        <div class="buttons"></div>
      </ha-card>`;
    this.shadowRoot.querySelector(".name").textContent = name ?? "風向";
    this._state = this.shadowRoot.querySelector(".state");
    this._buttons = this._entity.attributes.options.map((option) => {
      const button = document.createElement("button");
      button.title = option;
      if (option in angles) button.innerHTML = angleIcon(angles[option]);
      else if (option === swing) button.innerHTML = swingIcon;
      else button.textContent = option;
      button.addEventListener("click", () => this._hass.callService("select", "select_option", { entity_id: entity, option }));
      return button;
    });
    this.shadowRoot.querySelector(".buttons").append(...this._buttons);
  }
}

customElements.define("vane-card", VaneCard);
