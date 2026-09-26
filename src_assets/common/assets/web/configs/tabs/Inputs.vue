<script setup>
import { ref, computed } from 'vue'
import PlatformLayout from '../../PlatformLayout.vue'
import Checkbox from "../../Checkbox.vue";

const props = defineProps([
  'platform',
  'config'
])

const config = ref(props.config)

// Gamepad button definitions: JSON key, locale key, default key name
// Defaults match kDefaultGamepadMapping in gamepad.h
const gamepadButtons = [
  { id: 'a', locale: 'gamepad_btn_a', defaultKey: 'space' },
  { id: 'b', locale: 'gamepad_btn_b', defaultKey: 'e' },
  { id: 'x', locale: 'gamepad_btn_x', defaultKey: 'r' },
  { id: 'y', locale: 'gamepad_btn_y', defaultKey: 'f' },
  { id: 'left_bumper', locale: 'gamepad_btn_left_bumper', defaultKey: 'q' },
  { id: 'right_bumper', locale: 'gamepad_btn_right_bumper', defaultKey: 'tab' },
  { id: 'back', locale: 'gamepad_btn_back', defaultKey: 'tab' },
  { id: 'start', locale: 'gamepad_btn_start', defaultKey: 'escape' },
  { id: 'left_stick', locale: 'gamepad_btn_left_stick', defaultKey: 'shift' },
  { id: 'right_stick', locale: 'gamepad_btn_right_stick', defaultKey: 'v' },
  { id: 'dpad_up', locale: 'gamepad_btn_dpad_up', defaultKey: '1' },
  { id: 'dpad_down', locale: 'gamepad_btn_dpad_down', defaultKey: '3' },
  { id: 'dpad_left', locale: 'gamepad_btn_dpad_left', defaultKey: '4' },
  { id: 'dpad_right', locale: 'gamepad_btn_dpad_right', defaultKey: '2' },
  { id: 'left_trigger', locale: 'gamepad_btn_left_trigger', defaultKey: 'none' },
  { id: 'right_trigger', locale: 'gamepad_btn_right_trigger', defaultKey: 'none' },
]

// Stick-to-mouse settings: JSON key, default value
const stickDefaults = {
  left_stick_mouse: false,
  right_stick_mouse: true,
  left_stick_sensitivity: 15.0,
  right_stick_sensitivity: 15.0,
  left_stick_deadzone: 0.15,
  right_stick_deadzone: 0.15,
  mouse_invert_y: false,
  arrows_invert_y: false,
}

// All available key options
const keyOptions = [
  { value: 'none', label: 'None' },
  { value: 'space', label: 'Space' },
  { value: 'tab', label: 'Tab' },
  { value: 'return', label: 'Return' },
  { value: 'escape', label: 'Escape' },
  { value: 'backspace', label: 'Backspace' },
  { value: 'delete', label: 'Delete' },
  { value: 'shift', label: 'Shift' },
  { value: 'ctrl', label: 'Control' },
  { value: 'alt', label: 'Option' },
  { value: 'cmd', label: 'Command' },
  { value: 'capslock', label: 'Caps Lock' },
  { value: 'up', label: 'Up Arrow' },
  { value: 'down', label: 'Down Arrow' },
  { value: 'left', label: 'Left Arrow' },
  { value: 'right', label: 'Right Arrow' },
  { value: 'a', label: 'A' },
  { value: 'b', label: 'B' },
  { value: 'c', label: 'C' },
  { value: 'd', label: 'D' },
  { value: 'e', label: 'E' },
  { value: 'f', label: 'F' },
  { value: 'g', label: 'G' },
  { value: 'h', label: 'H' },
  { value: 'i', label: 'I' },
  { value: 'j', label: 'J' },
  { value: 'k', label: 'K' },
  { value: 'l', label: 'L' },
  { value: 'm', label: 'M' },
  { value: 'n', label: 'N' },
  { value: 'o', label: 'O' },
  { value: 'p', label: 'P' },
  { value: 'q', label: 'Q' },
  { value: 'r', label: 'R' },
  { value: 's', label: 'S' },
  { value: 't', label: 'T' },
  { value: 'u', label: 'U' },
  { value: 'v', label: 'V' },
  { value: 'w', label: 'W' },
  { value: 'x', label: 'X' },
  { value: 'y', label: 'Y' },
  { value: 'z', label: 'Z' },
  { value: '0', label: '0' },
  { value: '1', label: '1' },
  { value: '2', label: '2' },
  { value: '3', label: '3' },
  { value: '4', label: '4' },
  { value: '5', label: '5' },
  { value: '6', label: '6' },
  { value: '7', label: '7' },
  { value: '8', label: '8' },
  { value: '9', label: '9' },
  { value: 'f1', label: 'F1' },
  { value: 'f2', label: 'F2' },
  { value: 'f3', label: 'F3' },
  { value: 'f4', label: 'F4' },
  { value: 'f5', label: 'F5' },
  { value: 'f6', label: 'F6' },
  { value: 'f7', label: 'F7' },
  { value: 'f8', label: 'F8' },
  { value: 'f9', label: 'F9' },
  { value: 'f10', label: 'F10' },
  { value: 'f11', label: 'F11' },
  { value: 'f12', label: 'F12' },
  { value: 'comma', label: 'Comma' },
  { value: 'period', label: 'Period' },
  { value: 'slash', label: 'Slash' },
  { value: 'semicolon', label: 'Semicolon' },
  { value: 'quote', label: 'Quote' },
  { value: 'leftbracket', label: 'Left Bracket' },
  { value: 'rightbracket', label: 'Right Bracket' },
  { value: 'backslash', label: 'Backslash' },
  { value: 'minus', label: 'Minus' },
  { value: 'equals', label: 'Equals' },
  { value: 'grave', label: 'Grave (`)' },
  { value: 'home', label: 'Home' },
  { value: 'end', label: 'End' },
  { value: 'pageup', label: 'Page Up' },
  { value: 'pagedown', label: 'Page Down' },
]

// Parse the JSON mapping from config, falling back to defaults
const mappingObj = computed({
  get() {
    let parsed = {}
    if (config.value.gamepad_mapping) {
      try {
        parsed = JSON.parse(config.value.gamepad_mapping)
      } catch (e) {
        parsed = {}
      }
    }
    const result = {}
    for (const btn of gamepadButtons) {
      result[btn.id] = parsed[btn.id] || btn.defaultKey
    }
    for (const [key, def] of Object.entries(stickDefaults)) {
      result[key] = parsed[key] !== undefined ? parsed[key] : def
    }
    return result
  },
  set(val) {
    // Only store non-default entries
    const sparse = {}
    for (const btn of gamepadButtons) {
      if (val[btn.id] !== btn.defaultKey) {
        sparse[btn.id] = val[btn.id]
      }
    }
    for (const [key, def] of Object.entries(stickDefaults)) {
      if (val[key] !== undefined && val[key] !== def) {
        sparse[key] = val[key]
      }
    }
    config.value.gamepad_mapping = Object.keys(sparse).length > 0 ? JSON.stringify(sparse) : ''
  }
})

function updateMapping(buttonId, keyValue) {
  const current = { ...mappingObj.value }
  current[buttonId] = keyValue
  mappingObj.value = current
}

function updateStickSetting(key, value) {
  const current = { ...mappingObj.value }
  if (typeof stickDefaults[key] === 'boolean') {
    current[key] = value
  } else {
    current[key] = parseFloat(value)
  }
  mappingObj.value = current
}

function resetDefaults() {
  config.value.gamepad_mapping = ''
}

// Capture mode: polls /api/gamepad-state to detect raw button presses from Moonlight.
// The backend accumulates newly-pressed bits, so even quick taps are never missed.
// When a button is detected, its row is highlighted and scrolled into view.
const capturingButton = ref(null)
let captureTimeout = null
let capturePollInterval = null
let captureWarmedUp = false
let keyBlocker = null  // blocks emulated keystrokes from interfering with the UI

// Map known button flag bits to our button IDs
const flagToButtonId = {
  0x0001: 'dpad_up',
  0x0002: 'dpad_down',
  0x0004: 'dpad_left',
  0x0008: 'dpad_right',
  0x0010: 'start',
  0x0020: 'back',
  0x0040: 'left_stick',
  0x0080: 'right_stick',
  0x0100: 'left_bumper',
  0x0200: 'right_bumper',
  0x1000: 'a',
  0x2000: 'b',
  0x4000: 'x',
  0x8000: 'y',
  0x1000000: 'left_trigger',   // bit 24
  0x2000000: 'right_trigger',  // bit 25
}

const captureDetected = ref(null)
const captureDetectedFlag = ref(null)  // raw hex flag for unknown buttons

function startCapture(buttonId) {
  stopCapture()
  capturingButton.value = buttonId
  captureDetected.value = null
  captureDetectedFlag.value = null
  captureWarmedUp = false

  // Block emulated keystrokes from reaching the browser during capture
  keyBlocker = (e) => { e.preventDefault(); e.stopPropagation() }
  window.addEventListener('keydown', keyBlocker, true)
  window.addEventListener('keyup', keyBlocker, true)

  // First poll clears any stale pending presses, second poll onwards detect real presses
  capturePollInterval = setInterval(async () => {
    try {
      const resp = await fetch('./api/gamepad-state')
      const data = await resp.json()
      const pending = data.pendingPresses || 0

      // Skip the first poll to drain stale presses
      if (!captureWarmedUp) {
        captureWarmedUp = true
        return
      }

      if (pending === 0) return

      // Find the first matching known button
      for (const [flag, btnId] of Object.entries(flagToButtonId)) {
        if (pending & parseInt(flag)) {
          captureDetected.value = btnId
          captureDetectedFlag.value = null
          const el = document.getElementById('gamepad-row-' + btnId)
          if (el) el.scrollIntoView({ behavior: 'smooth', block: 'center' })
          stopCapture()
          setTimeout(() => { captureDetected.value = null }, 3000)
          return
        }
      }

      // Unknown/foreign button flag — show the raw hex value
      captureDetectedFlag.value = '0x' + pending.toString(16).toUpperCase()
      stopCapture()
      setTimeout(() => { captureDetectedFlag.value = null }, 5000)
    } catch (e) {
      // API not available
    }
  }, 100)

  captureTimeout = setTimeout(stopCapture, 10000)
}

function stopCapture() {
  if (keyBlocker) {
    window.removeEventListener('keydown', keyBlocker, true)
    window.removeEventListener('keyup', keyBlocker, true)
    keyBlocker = null
  }
  if (capturePollInterval) {
    clearInterval(capturePollInterval)
    capturePollInterval = null
  }
  if (captureTimeout) {
    clearTimeout(captureTimeout)
    captureTimeout = null
  }
  capturingButton.value = null
}
</script>

<template>
  <div id="input" class="config-page">
    <!-- Enable Gamepad Input -->
    <Checkbox class="mb-3"
              id="controller"
              locale-prefix="config"
              v-model="config.controller"
              default="true"
    ></Checkbox>

    <!-- Emulated Gamepad Type -->
    <div class="mb-3" v-if="config.controller === 'enabled' && platform !== 'macos'">
      <label for="gamepad" class="form-label">{{ $t('config.gamepad') }}</label>
      <select id="gamepad" class="form-select" v-model="config.gamepad">
        <option value="auto">{{ $t('_common.auto') }}</option>

        <PlatformLayout :platform="platform">
          <template #freebsd>
            <option value="switch">{{ $t("config.gamepad_switch") }}</option>
            <option value="xone">{{ $t("config.gamepad_xone") }}</option>
          </template>

          <template #linux>
            <option value="ds5">{{ $t("config.gamepad_ds5") }}</option>
            <option value="switch">{{ $t("config.gamepad_switch") }}</option>
            <option value="xone">{{ $t("config.gamepad_xone") }}</option>
          </template>

          <template #windows>
            <option value="ds4">{{ $t('config.gamepad_ds4') }}</option>
            <option value="x360">{{ $t('config.gamepad_x360') }}</option>
          </template>
        </PlatformLayout>
      </select>
      <div class="form-text">{{ $t('config.gamepad_desc') }}</div>
    </div>

    <!-- Additional options based on gamepad type -->
    <template v-if="config.controller === 'enabled'">
      <template v-if="config.gamepad === 'ds4' || config.gamepad === 'ds5' || (config.gamepad === 'auto' && platform !== 'macos')">
        <div class="mb-3 accordion">
          <div class="accordion-item">
            <h2 class="accordion-header">
              <button class="accordion-button" type="button" data-bs-toggle="collapse"
                      data-bs-target="#panelsStayOpen-collapseOne">
                {{ $t(config.gamepad === 'ds4' ? 'config.gamepad_ds4_manual' : (config.gamepad === 'ds5' ? 'config.gamepad_ds5_manual' : 'config.gamepad_auto')) }}
              </button>
            </h2>
            <div id="panelsStayOpen-collapseOne" class="accordion-collapse collapse show"
                 aria-labelledby="panelsStayOpen-headingOne">
              <div class="accordion-body">
                <!-- Automatic detection options (for Windows and Linux) -->
                <template v-if="config.gamepad === 'auto' && (platform === 'windows' || platform === 'linux')">
                  <!-- Gamepad with motion-capability as DS4(Windows)/DS5(Linux) -->
                  <Checkbox class="mb-3"
                            id="motion_as_ds4"
                            locale-prefix="config"
                            v-model="config.motion_as_ds4"
                            default="true"
                  ></Checkbox>
                  <!-- Gamepad with touch-capability as DS4(Windows)/DS5(Linux) -->
                  <Checkbox class="mb-3"
                            id="touchpad_as_ds4"
                            locale-prefix="config"
                            v-model="config.touchpad_as_ds4"
                            default="true"
                  ></Checkbox>
                </template>
                <!-- DS4 option: DS4 back button as touchpad click (on Automatic: Windows only) -->
                <template v-if="config.gamepad === 'ds4' || (config.gamepad === 'auto' && platform === 'windows')">
                  <Checkbox class="mb-3"
                            id="ds4_back_as_touchpad_click"
                            locale-prefix="config"
                            v-model="config.ds4_back_as_touchpad_click"
                            default="true"
                  ></Checkbox>
                </template>
                <!-- DS5 Option: Controller MAC randomization (on Automatic: Linux only) -->
                <template v-if="config.gamepad === 'ds5' || (config.gamepad === 'auto' && platform === 'linux')">
                  <Checkbox class="mb-3"
                            id="ds5_inputtino_randomize_mac"
                            locale-prefix="config"
                            v-model="config.ds5_inputtino_randomize_mac"
                            default="true"
                  ></Checkbox>
                </template>
              </div>
            </div>
          </div>
        </div>
      </template>
    </template>

    <!-- Gamepad Backend (macOS only) -->
    <div class="mb-3" v-if="platform === 'macos' && config.controller === 'enabled'">
      <label for="gamepad_backend" class="form-label">{{ $t('config.gamepad_backend') }}</label>
      <select id="gamepad_backend" class="form-select" v-model="config.gamepad_backend">
        <option value="auto">{{ $t('config.gamepad_backend_auto') }}</option>
        <option value="hid">{{ $t('config.gamepad_backend_hid') }}</option>
        <option value="keyboard_mouse">{{ $t('config.gamepad_backend_keyboard_mouse') }}</option>
        <option value="xinput_bridge">{{ $t('config.gamepad_backend_xinput_bridge') }}</option>
      </select>
      <div class="form-text">{{ $t('config.gamepad_backend_desc') }}</div>
    </div>

    <!-- XInput Bridge Port (macOS only) -->
    <div class="mb-3" v-if="platform === 'macos' && config.controller === 'enabled' && config.gamepad_backend === 'xinput_bridge'">
      <label for="xinput_bridge_port" class="form-label">{{ $t('config.xinput_bridge_port') }}</label>
      <input type="number" class="form-control" id="xinput_bridge_port" placeholder="47600" min="1" max="65535"
             v-model="config.xinput_bridge_port" />
      <div class="form-text">{{ $t('config.xinput_bridge_port_desc') }}</div>
    </div>

    <!-- Gamepad Button Mapping (macOS only, keyboard/mouse emulation) -->
    <div class="mb-3" v-if="platform === 'macos' && config.controller === 'enabled' && config.gamepad_backend !== 'xinput_bridge'">
      <label class="form-label">{{ $t('config.gamepad_mapping') }}</label>
      <div class="form-text mb-2">{{ $t('config.gamepad_mapping_desc') }}</div>
      <div class="table-responsive">
        <table class="table table-sm table-bordered align-middle">
          <thead>
            <tr>
              <th>Button</th>
              <th>Mapped Key</th>
              <th style="width: 120px;"></th>
            </tr>
          </thead>
          <tbody>
            <tr v-for="btn in gamepadButtons" :key="btn.id" :id="'gamepad-row-' + btn.id"
                :class="{ 'table-warning': captureDetected === btn.id }">
              <td>{{ $t('config.' + btn.locale) }}</td>
              <td>
                <select class="form-select form-select-sm"
                        :value="mappingObj[btn.id]"
                        @change="updateMapping(btn.id, $event.target.value)">
                  <option v-for="opt in keyOptions" :key="opt.value" :value="opt.value">{{ opt.label }}</option>
                </select>
              </td>
              <td>
                <button class="btn btn-sm btn-outline-secondary w-100"
                        @click="startCapture(btn.id)"
                        :disabled="capturingButton !== null && capturingButton !== btn.id">
                  <span v-if="capturingButton === btn.id" class="capture-pulse">
                    {{ $t('config.gamepad_capture_listening') }}
                  </span>
                  <span v-else>{{ $t('config.gamepad_capture') }}</span>
                </button>
              </td>
            </tr>
          </tbody>
        </table>
      </div>
      <button class="btn btn-sm btn-outline-warning" @click="resetDefaults">
        {{ $t('config.gamepad_reset_defaults') }}
      </button>
      <div v-if="captureDetectedFlag" class="alert alert-info mt-2 mb-0">
        Unknown button flag detected: <strong>{{ captureDetectedFlag }}</strong>
      </div>

      <!-- Analog Stick Mouse Control -->
      <label class="form-label mt-4">{{ $t('config.gamepad_stick_mouse') }}</label>
      <div class="form-text mb-2">{{ $t('config.gamepad_stick_mouse_desc') }}</div>
      <div class="row g-3">
        <!-- Left Stick -->
        <div class="col-md-6">
          <div class="card">
            <div class="card-body">
              <div class="form-check form-switch mb-2">
                <input class="form-check-input" type="checkbox" id="left_stick_mouse"
                       :checked="mappingObj.left_stick_mouse"
                       @change="updateStickSetting('left_stick_mouse', $event.target.checked)">
                <label class="form-check-label" for="left_stick_mouse">{{ $t('config.gamepad_left_stick_mouse') }}</label>
              </div>
              <template v-if="mappingObj.left_stick_mouse">
                <div class="mb-2">
                  <label for="left_stick_sensitivity" class="form-label form-label-sm">{{ $t('config.gamepad_sensitivity') }}</label>
                  <input type="number" class="form-control form-control-sm" id="left_stick_sensitivity"
                         :value="mappingObj.left_stick_sensitivity" step="0.5" min="1" max="100"
                         @change="updateStickSetting('left_stick_sensitivity', $event.target.value)">
                </div>
                <div class="mb-0">
                  <label for="left_stick_deadzone" class="form-label form-label-sm">{{ $t('config.gamepad_deadzone') }}</label>
                  <input type="number" class="form-control form-control-sm" id="left_stick_deadzone"
                         :value="mappingObj.left_stick_deadzone" step="0.01" min="0" max="1"
                         @change="updateStickSetting('left_stick_deadzone', $event.target.value)">
                </div>
              </template>
            </div>
          </div>
        </div>
        <!-- Right Stick -->
        <div class="col-md-6">
          <div class="card">
            <div class="card-body">
              <div class="form-check form-switch mb-2">
                <input class="form-check-input" type="checkbox" id="right_stick_mouse"
                       :checked="mappingObj.right_stick_mouse"
                       @change="updateStickSetting('right_stick_mouse', $event.target.checked)">
                <label class="form-check-label" for="right_stick_mouse">{{ $t('config.gamepad_right_stick_mouse') }}</label>
              </div>
              <template v-if="mappingObj.right_stick_mouse">
                <div class="mb-2">
                  <label for="right_stick_sensitivity" class="form-label form-label-sm">{{ $t('config.gamepad_sensitivity') }}</label>
                  <input type="number" class="form-control form-control-sm" id="right_stick_sensitivity"
                         :value="mappingObj.right_stick_sensitivity" step="0.5" min="1" max="100"
                         @change="updateStickSetting('right_stick_sensitivity', $event.target.value)">
                </div>
                <div class="mb-0">
                  <label for="right_stick_deadzone" class="form-label form-label-sm">{{ $t('config.gamepad_deadzone') }}</label>
                  <input type="number" class="form-control form-control-sm" id="right_stick_deadzone"
                         :value="mappingObj.right_stick_deadzone" step="0.01" min="0" max="1"
                         @change="updateStickSetting('right_stick_deadzone', $event.target.value)">
                </div>
              </template>
            </div>
          </div>
        </div>
      </div>
      <div class="mt-3">
        <div class="form-check form-switch mb-1"
             v-if="mappingObj.left_stick_mouse || mappingObj.right_stick_mouse">
          <input class="form-check-input" type="checkbox" id="mouse_invert_y"
                 :checked="mappingObj.mouse_invert_y"
                 @change="updateStickSetting('mouse_invert_y', $event.target.checked)">
          <label class="form-check-label" for="mouse_invert_y">{{ $t('config.gamepad_mouse_invert_y') }}</label>
        </div>
        <div class="form-check form-switch"
             v-if="!mappingObj.left_stick_mouse || !mappingObj.right_stick_mouse">
          <input class="form-check-input" type="checkbox" id="arrows_invert_y"
                 :checked="mappingObj.arrows_invert_y"
                 @change="updateStickSetting('arrows_invert_y', $event.target.checked)">
          <label class="form-check-label" for="arrows_invert_y">{{ $t('config.gamepad_arrows_invert_y') }}</label>
        </div>
      </div>
    </div>

    <!-- Home/Guide Button Emulation Timeout -->
    <div class="mb-3" v-if="config.controller === 'enabled'">
      <label for="back_button_timeout" class="form-label">{{ $t('config.back_button_timeout') }}</label>
      <input type="text" class="form-control" id="back_button_timeout" placeholder="-1"
             v-model="config.back_button_timeout" />
      <div class="form-text">{{ $t('config.back_button_timeout_desc') }}</div>
    </div>

    <!-- Enable Keyboard Input -->
    <hr>
    <Checkbox class="mb-3"
              id="keyboard"
              locale-prefix="config"
              v-model="config.keyboard"
              default="true"
    ></Checkbox>

    <!-- Key Repeat Delay-->
    <div class="mb-3" v-if="config.keyboard === 'enabled' && platform === 'windows'">
      <label for="key_repeat_delay" class="form-label">{{ $t('config.key_repeat_delay') }}</label>
      <input type="text" class="form-control" id="key_repeat_delay" placeholder="500"
             v-model="config.key_repeat_delay" />
      <div class="form-text">{{ $t('config.key_repeat_delay_desc') }}</div>
    </div>

    <!-- Key Repeat Frequency-->
    <div class="mb-3" v-if="config.keyboard === 'enabled' && platform === 'windows'">
      <label for="key_repeat_frequency" class="form-label">{{ $t('config.key_repeat_frequency') }}</label>
      <input type="text" class="form-control" id="key_repeat_frequency" placeholder="24.9"
             v-model="config.key_repeat_frequency" />
      <div class="form-text">{{ $t('config.key_repeat_frequency_desc') }}</div>
    </div>

    <!-- Always send scancodes -->
    <Checkbox v-if="config.keyboard === 'enabled' && platform === 'windows'"
              class="mb-3"
              id="always_send_scancodes"
              locale-prefix="config"
              v-model="config.always_send_scancodes"
              default="true"
    ></Checkbox>

    <!-- Mapping Key AltRight to Key Windows -->
    <Checkbox v-if="config.keyboard === 'enabled'"
              class="mb-3"
              id="key_rightalt_to_key_win"
              locale-prefix="config"
              v-model="config.key_rightalt_to_key_win"
              default="false"
    ></Checkbox>

    <!-- Enable Mouse Input -->
    <hr>
    <Checkbox class="mb-3"
              id="mouse"
              locale-prefix="config"
              v-model="config.mouse"
              default="true"
    ></Checkbox>

    <!-- High resolution scrolling support -->
    <Checkbox v-if="config.mouse === 'enabled'"
              class="mb-3"
              id="high_resolution_scrolling"
              locale-prefix="config"
              v-model="config.high_resolution_scrolling"
              default="true"
    ></Checkbox>

    <!-- Native pen/touch support -->
    <Checkbox v-if="config.mouse === 'enabled'"
              class="mb-3"
              id="native_pen_touch"
              locale-prefix="config"
              v-model="config.native_pen_touch"
              default="true"
    ></Checkbox>
  </div>
</template>

<style scoped>
@keyframes pulse-bg {
  0%, 100% { opacity: 1; }
  50% { opacity: 0.5; }
}
.capture-pulse {
  animation: pulse-bg 1s ease-in-out infinite;
}
</style>
