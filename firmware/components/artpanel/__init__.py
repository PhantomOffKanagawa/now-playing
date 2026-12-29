"""The panel as a part of ESPHome. scripts/esphome.mjs puts Pimoroni's driver and bitbank's decoders beside this file."""
import json
from pathlib import Path

import esphome.codegen as cg
from esphome.core import CORE
import esphome.config_validation as cv
from esphome.const import CONF_ID

from esphome.core.entity_helpers import setup_entity

AUTO_LOAD = ["camera"]
DEPENDENCIES = ["wifi", "api", "logger", "captive_portal", "web_server_base"]
ns = cg.esphome_ns.namespace("artpanel")
PanelCamera = ns.class_("PanelCamera", cg.Component, cg.EntityBase)
ArtPanel = ns.class_("ArtPanel", cg.Component)
CONF_TITLE = "title"
CONF_HOTSPOT = "hotspot"
CONF_HOTSPOT_PASSWORD = "hotspot_password"
CONF_SETTINGS_PAGE = "settings_page"
CONF_UPDATE = "update"
CONF_CLOCK = "clock"


def hotspot_password(value):
    """Empty: every panel makes its own and shows it on its LEDs. Otherwise what Wi-Fi takes for a password."""
    value = cv.string_strict(value)
    if value and not 8 <= len(value) <= 63:
        raise cv.Invalid("The password of the panel's own network has 8 to 63 letters, or is empty")
    return value


CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(ArtPanel),
        cv.Required("camera"): cv.ENTITY_BASE_SCHEMA.extend({
            cv.GenerateID(): cv.declare_id(PanelCamera)
        }),
        cv.Optional(CONF_TITLE, default="Now Playing"): cv.string_strict,
        cv.Optional(CONF_HOTSPOT, default="Now Playing"): cv.ssid,
        cv.Optional(CONF_HOTSPOT_PASSWORD, default=""): hotspot_password,
        cv.Optional(CONF_SETTINGS_PAGE): cv.use_id(cg.esphome_ns.namespace("web_server").class_("WebServer")),
        cv.Optional(CONF_UPDATE): cv.use_id(cg.esphome_ns.namespace("http_request").class_("HttpRequestUpdate")),
        cv.Optional(CONF_CLOCK): cv.use_id(cg.esphome_ns.namespace("time").class_("RealTimeClock")),
    }
).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    cg.add_define("USE_CAMERA")
    camera = config["camera"]
    preview = cg.new_Pvariable(camera[CONF_ID])
    await setup_entity(preview, camera, "camera")
    await cg.register_component(preview, camera)
    cg.add(preview.set_panel(var))
    cg.add(var.hotspot(config[CONF_HOTSPOT], config[CONF_HOTSPOT_PASSWORD]))
    cg.add_define("ARTPANEL_BOARD", "matrix_portal_s3" if CORE.is_esp32 else "cosmic_unicorn")
    cg.add_define("PROJECT_TITLE", config[CONF_TITLE])
    cg.add_define("PROJECT_HOTSPOT", config[CONF_HOTSPOT])
    if CONF_SETTINGS_PAGE in config:
        cg.add(var.settings_page(await cg.get_variable(config[CONF_SETTINGS_PAGE])))
    if CONF_UPDATE in config:
        cg.add(var.updates(await cg.get_variable(config[CONF_UPDATE])))
    if CONF_CLOCK in config:
        cg.add(var.set_clock(await cg.get_variable(config[CONF_CLOCK])))
    places = json.loads((Path(__file__).parent / "places.json").read_text())
    for folder in places["include"]:
        cg.add_build_flag("-I" + folder)
    for folder in places["hide"]:  # or messages of the compiler would name this computer's user and folders
        cg.add_build_flag(f"-ffile-prefix-map={folder}=.")
    cg.add_build_flag("-DZ_PREFIX")  # PNGdec's zlib under names of its own, beside any other zlib
    cg.add_build_flag("-Wno-misleading-indentation")
    if CORE.is_esp32:
        cg.add_build_flag("-DARTPANEL_SIDE=64")
        return
    cg.add_build_flag("-Wl,-Map=firmware.map")
    cg.add(cg.RawExpression("artpanel::guard_updates()"))  # verify.cpp: from here on a new program has to be signed, when this one holds a key
