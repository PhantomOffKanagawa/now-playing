"""Expose the panel's guarded check through ESPHome's native update API."""
import esphome.config_validation as cv
import esphome.codegen as cg
from esphome.components import update
from esphome.components.http_request.update import HttpRequestUpdate

from . import ArtPanel, ns

PanelUpdate = ns.class_("PanelUpdate", update.UpdateEntity)
CONFIG_SCHEMA = update.update_schema(PanelUpdate).extend({
    cv.Required("panel"): cv.use_id(ArtPanel),
    cv.Required("transport"): cv.use_id(HttpRequestUpdate),
})


async def to_code(config):
    entity = await update.new_update(config)
    panel = await cg.get_variable(config["panel"])
    transport = await cg.get_variable(config["transport"])
    cg.add(entity.bind(panel, transport))
