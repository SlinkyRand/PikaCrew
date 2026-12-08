# PikaCrew

PikaCrew runs addressable RGB LEDs on ESP32 controllers for wearable harnesses, home installations, and stage lighting. Home Assistant assigns devices to lighting plans over MQTT, and SweetLight can drive them over Art-Net in Show Control mode.

## How it works

| Mode             | What the LEDs do                                                                                                              |
| ---------------- | ----------------------------------------------------------------------------------------------------------------------------- |
| **Preset**       | Show the assigned Home Assistant plan color. Before the first plan arrives, the controller runs its local fallback animation. |
| **Show Control** | Use live Art-Net frames. If the feed goes stale, the controller returns to its fallback animation.                            |
| **Standby**      | Keep the LEDs dark while listening for commands.                                                                              |

The Home Assistant dashboard provides three plans with independent color and speed settings. Drag a device between plans or use its assignment dropdown. **Sync All** assigns every device to Plan 1. Each ESP32 has a hardware-derived ID, so two devices can share a firmware profile and Art-Net universe while remaining individually addressable in Home Assistant.

## Repository layout

| Path                                                             | Purpose                                                                                                    |
| ---------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------- |
| `arduino/devices/<Device>/<Device>.ino`                          | Upload sketch with the device name, profile selection, and exact LED counts.                               |
| `arduino/libraries/PikaCrewFirmware/src/profiles/`               | Shared hardware profiles with GPIO assignments, output order, render layout, and default Art-Net universe. |
| `arduino/libraries/PikaCrewFirmware/src/PikaCrewFirmware.h`      | Shared MQTT, Art-Net, and rendering code, including `setup()` and `loop()`.                                |
| `home-assistant/custom_components/pikacrew_plans/`               | Integration that discovers devices and saves plan settings and assignments.                                |
| `home-assistant/www/pikacrew-plan-board.js`                      | Custom dashboard card.                                                                                     |
| `home-assistant/automations/publish_assigned_plan_settings.yaml` | Publishes the assigned color and speed to each device over MQTT.                                           |
| `scripts/Deploy-PikaCrewIntegration.ps1`                         | Windows helper that copies the integration's `__init__.py` to Home Assistant over Samba.                   |

## Build and flash an ESP32

1. Set Arduino IDE's **Sketchbook location** to this repo's `arduino/` folder. Install the **esp32** board package, **FastLED**, and **PubSubClient3**. PubSubClient3 uses the header `<PubSubClient.h>`. If Arduino finds both MQTT libraries, check the build log for the one it selected.
2. In `arduino/libraries/PikaCrewFirmware/src/`, copy `PikaCrewSecrets.example.h` to `PikaCrewSecrets.h`. Fill in your Wi-Fi and MQTT settings. Keep the real secrets file local and ensure Git ignores it.
3. Open the matching device sketch. For the original male harness, open `arduino/devices/PikaCrewMaleV1/PikaCrewMaleV1.ino`. Select the ESP32 board and COM port, run **Verify**, then upload.

The sketch you open selects the profile. The COM port selects the physical controller. To add another unit with the same wiring, reuse the profile and put that unit's LED counts in its own upload sketch. Keep archived standalone sketches outside the active sketch folder. The retired `PikaCrew_LED_ESP_smarthome.ino` may contain credentials.

## Set up Home Assistant

1. Start the Home Assistant VM. Make sure the MQTT broker and Home Assistant MQTT integration are running. Install and start the **Samba share** app if deploying from Windows.
2. In Windows File Explorer, open `\\YOUR-HA-IP\config`. You should see `configuration.yaml` in that folder.
3. Copy `home-assistant/custom_components/pikacrew_plans/` into `config/custom_components/`. Copy `home-assistant/www/pikacrew-plan-board.js` into `config/www/`. Add the following top-level entry to `configuration.yaml`, then restart Home Assistant.

   ```yaml
   pikacrew_plans:
   ```

4. In **Settings → Dashboards → ⋮ → Resources**, add `/local/pikacrew-plan-board.js?v=3` as a **JavaScript module**. Enable **Advanced Mode** in your profile if Resources is hidden. Add a Manual card with:

   ```yaml
   type: custom:pikacrew-plan-board
   ```

5. In **Settings → Automations & scenes**, open **PikaCrew - Publish assigned plan settings**, or create it on a fresh install. Choose **Edit in YAML**, paste the contents of `publish_assigned_plan_settings.yaml`, and save.
6. Put one ESP32 in **Preset** and move it between two plans with different colors. Its LEDs should follow the new plan. Check the automation trace for the MQTT topic and payload if the color stays the same.

### Deploy a Python update from Windows

With Home Assistant and Samba running, open PowerShell in the repo root. The PowerShell terminal in Antigravity works.

```powershell
.\scripts\Deploy-PikaCrewIntegration.ps1
```

The script reads `MQTT_HOST` from the local secrets header and uses it as the Samba host. This assumes the broker and the Samba share are on the same Home Assistant VM. It copies `__init__.py`. Copy any changes to `manifest.json` or `services.yaml` separately, then restart Home Assistant to load the integration update. For dashboard JavaScript changes, copy the new file into `config/www/`, bump the resource URL's version suffix, and refresh the dashboard.

## MQTT plan messages

Home Assistant publishes to `pikacrew/<hardware-id>/plan/set`. A payload of `2864ff,2` means RGB color `#2864ff` at Medium speed. The speed index runs from 0 (Super Slow) to 4 (Super Fast). The broker retains the latest plan message so a reconnecting device can pick it up.

The firmware currently renders MQTT plan colors as solid in Preset. A speed change becomes visible when the selected animation uses it. The bookcase's stacked fallback ripple staggers shelves from top to bottom. Full perimeter routing for the queen bed and TV, TV picture sync, per-device Art-Net universe overrides, and multi-universe pixel mapping are planned.
