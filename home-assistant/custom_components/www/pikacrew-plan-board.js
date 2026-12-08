class PikaCrewPlanBoard extends HTMLElement {
  setConfig() {
    if (this.shadowRoot) return;
    const root = this.attachShadow({ mode: "open" });
    root.innerHTML = `
      <style>
        ha-card { padding: 16px; }
        header { display: flex; justify-content: space-between; align-items: center; }
        h2, h3 { margin: 0 0 8px; }
        #board { display: grid; grid-template-columns: repeat(auto-fit, minmax(180px, 1fr)); gap: 12px; }
        section { border: 1px solid var(--divider-color); border-radius: 10px; padding: 12px; min-height: 70px; }
        section.over { outline: 2px solid var(--primary-color); }
        .controls { display: flex; flex-wrap: wrap; gap: 8px 12px; margin-bottom: 12px; }
        .controls label { display: flex; align-items: center; gap: 6px; }
        .controls input { width: 40px; height: 32px; cursor: pointer; }
        .device { display: flex; justify-content: space-between; align-items: center; gap: 8px; margin-top: 8px; cursor: grab; }
        select, button { font: inherit; color: inherit; background: var(--card-background-color); border: 1px solid var(--divider-color); border-radius: 6px; padding: 6px; }
      </style>
      <ha-card>
        <header><h2>PikaCrew plans</h2><button type="button">Sync All</button></header>
        <p id="status" role="status" hidden></p>
        <div id="board"></div>
      </ha-card>`;
    root.querySelector("button").onclick = () => this.run("sync_all");
    this.render();
  }

  set hass(hass) {
    this._hass = hass;
    this.render();
  }

  async run(action, data = {}) {
    const status = this.shadowRoot.querySelector("#status");
    status.hidden = true;
    try {
      await this._hass.callService("pikacrew_plans", action, data);
    } catch (error) {
      status.textContent = error.message || "Could not update the assignment.";
      status.hidden = false;
      this._snapshot = undefined;
      this.render();
    }
  }

  render() {
    if (!this.shadowRoot || !this._hass) return;
    const state = this._hass.states["pikacrew_plans.board"];
    const devices = state?.attributes.devices;
    const plans = state?.attributes.plans;
    const snapshot = JSON.stringify([devices, plans]);
    if (snapshot === this._snapshot) return;
    this._snapshot = snapshot;
    const board = this.shadowRoot.querySelector("#board");
    this.shadowRoot.querySelector("button").disabled = !devices?.length;
    board.replaceChildren();
    if (!devices) {
      board.textContent = "PikaCrew Plans integration is unavailable.";
      return;
    }
    for (const plan of [1, 2, 3]) {
      const column = document.createElement("section");
      const heading = document.createElement("h3");
      heading.textContent = `Plan ${plan}`;
      column.append(heading);
      if (plans?.[plan]) {
        const controls = document.createElement("div");
        controls.className = "controls";
        const colorLabel = document.createElement("label");
        colorLabel.textContent = "Color";
        const color = document.createElement("input");
        color.type = "color";
        color.value = plans[plan].color;
        color.onchange = () => this.run("update_plan", { plan, color: color.value });
        colorLabel.append(color);
        const speedLabel = document.createElement("label");
        speedLabel.textContent = "Speed";
        const speed = document.createElement("select");
        for (const option of ["Super Slow", "Slow", "Medium", "Fast", "Super Fast"]) {
          speed.add(new Option(option));
        }
        speed.value = plans[plan].speed;
        speed.onchange = () => this.run("update_plan", { plan, speed: speed.value });
        speedLabel.append(speed);
        controls.append(colorLabel, speedLabel);
        column.append(controls);
      }
      column.ondragover = (event) => {
        if (!event.dataTransfer.types.includes("application/x-pikacrew-device")) return;
        event.preventDefault();
        event.dataTransfer.dropEffect = "move";
        column.classList.add("over");
      };
      column.ondragleave = (event) => {
        if (!column.contains(event.relatedTarget)) column.classList.remove("over");
      };
      column.ondrop = (event) => {
        column.classList.remove("over");
        const id = event.dataTransfer.getData("application/x-pikacrew-device");
        if (!id) return;
        event.preventDefault();
        const device = devices.find((item) => item.id === id);
        if (device && device.plan !== plan) this.run("assign", { device_id: id, plan });
      };
      for (const device of devices.filter((item) => item.plan === plan)) {
        const tile = document.createElement("div");
        tile.className = "device";
        tile.draggable = true;
        tile.ondragstart = (event) => {
          event.dataTransfer.effectAllowed = "move";
          event.dataTransfer.setData("application/x-pikacrew-device", device.id);
        };
        tile.ondragend = () => {
          board.querySelectorAll(".over").forEach((zone) => zone.classList.remove("over"));
        };
        const name = document.createElement("span");
        name.textContent = device.name;
        const select = document.createElement("select");
        select.setAttribute("aria-label", `Plan for ${device.name}`);
        for (const option of [1, 2, 3]) {
          select.add(new Option(`Plan ${option}`, option));
        }
        select.value = device.plan;
        select.onchange = () => {
          const next = Number(select.value);
          select.value = device.plan;
          this.run("assign", { device_id: device.id, plan: next });
        };
        tile.append(name, select);
        column.append(tile);
      }
      board.append(column);
    }
  }
}

customElements.define("pikacrew-plan-board", PikaCrewPlanBoard);