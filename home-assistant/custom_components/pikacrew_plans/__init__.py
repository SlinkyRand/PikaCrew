"""Persist plan assignments for MQTT-discovered PikaCrew devices."""

import asyncio
import re

import voluptuous as vol

from homeassistant.const import EVENT_HOMEASSISTANT_STARTED
from homeassistant.core import callback
from homeassistant.exceptions import HomeAssistantError
from homeassistant.helpers import device_registry as dr
from homeassistant.helpers.storage import Store

DOMAIN = "pikacrew_plans"
STATE_ENTITY = "pikacrew_plans.board"
DEFAULT_PLAN = 1
PLANS = ("1", "2", "3")
SPEEDS = ("Super Slow", "Slow", "Medium", "Fast", "Super Fast")
DEFAULT_SETTINGS = {
    "1": {"color": "#ff9141", "speed": "Medium"},
    "2": {"color": "#2864ff", "speed": "Medium"},
    "3": {"color": "#a541ff", "speed": "Medium"},
}
HARDWARE_ID = re.compile(r"pikacrew_[0-9A-Fa-f]{12}")
CONFIG_SCHEMA = vol.Schema({DOMAIN: vol.Schema({})}, extra=vol.ALLOW_EXTRA)


async def async_setup(hass, config):
    """Load assignments and expose actions and dashboard state."""
    registry = dr.async_get(hass)
    store = Store(hass, 1, DOMAIN)
    saved = await store.async_load()
    assignments = saved["assignments"] if saved is not None else {}
    saved_plans = saved.get("plans", {}) if saved is not None else {}
    plans = {plan: {**DEFAULT_SETTINGS[plan], **saved_plans.get(plan, {})} for plan in PLANS}
    lock = asyncio.Lock()

    def devices():
        enrolled = {}
        for entry in registry.devices.values():
            for namespace, identifier in entry.identifiers:
                if namespace == "mqtt" and HARDWARE_ID.fullmatch(identifier):
                    enrolled[identifier] = entry.name_by_user or entry.name or identifier
        return enrolled

    def publish():
        hass.states.async_set(
            STATE_ENTITY, "ready",
            {"devices": [
                {"id": identifier, "name": name,
                 "plan": assignments.get(identifier, DEFAULT_PLAN)}
                for identifier, name in sorted(
                    devices().items(), key=lambda pair: (pair[1].casefold(), pair[0])
                )
            ], "plans": plans},
        )

    async def save(updated_assignments, updated_plans):
        nonlocal assignments, plans
        if updated_assignments != assignments or updated_plans != plans:
            await store.async_save({"assignments": updated_assignments, "plans": updated_plans})
            assignments, plans = updated_assignments, updated_plans
        publish()

    async def assign(call):
        identifier, plan = call.data["device_id"], call.data["plan"]
        async with lock:
            if identifier not in devices():
                raise HomeAssistantError("This PikaCrew harness is not in the device registry.")
            updated = dict(assignments)
            if plan == DEFAULT_PLAN:
                updated.pop(identifier, None)
            else:
                updated[identifier] = plan
            await save(updated, plans)

    async def sync_all(call):
        async with lock:
            await save({}, plans)

    async def update_plan(call):
        plan = str(call.data["plan"])
        changes = {key: call.data[key] for key in ("color", "speed") if key in call.data}
        if "color" in changes:
            changes["color"] = changes["color"].lower()
        async with lock:
            await save(assignments, {**plans, plan: {**plans[plan], **changes}})

    @callback
    def registry_changed(event):
        publish()

    hass.bus.async_listen(dr.EVENT_DEVICE_REGISTRY_UPDATED, registry_changed)
    hass.bus.async_listen_once(EVENT_HOMEASSISTANT_STARTED, registry_changed)
    hass.services.async_register(DOMAIN, "assign", assign, schema=vol.Schema({
        vol.Required("device_id"): vol.All(str, vol.Match(r"^pikacrew_[0-9A-Fa-f]{12}$")),
        vol.Required("plan"): vol.All(vol.In((1, 2, 3)), vol.Coerce(int)),
    }))
    hass.services.async_register(DOMAIN, "sync_all", sync_all, schema=vol.Schema({}))
    hass.services.async_register(DOMAIN, "update_plan", update_plan, schema=vol.Schema({
        vol.Required("plan"): vol.All(vol.In((1, 2, 3)), vol.Coerce(int)),
        vol.Optional("color"): vol.All(str, vol.Match(r"^#[0-9A-Fa-f]{6}\Z")),
        vol.Optional("speed"): vol.In(SPEEDS),
    }))
    publish()
    return True