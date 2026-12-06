"""Ceiling fan: six speeds and direction."""
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import fan
from esphome.const import CONF_ID

from .. import CONF_DAV_RF_ID, HUB_CHILD_SCHEMA, dav_rf_ns

DEPENDENCIES = ["dav_rf"]

DavRfFan = dav_rf_ns.class_("DavRfFan", cg.Component, fan.Fan)

if hasattr(fan, "fan_schema"):
    _BASE_SCHEMA = fan.fan_schema(DavRfFan)
else:  # older ESPHome
    _BASE_SCHEMA = fan.FAN_SCHEMA.extend({cv.GenerateID(): cv.declare_id(DavRfFan)})

CONFIG_SCHEMA = _BASE_SCHEMA.extend(HUB_CHILD_SCHEMA).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await fan.register_fan(var, config)

    hub = await cg.get_variable(config[CONF_DAV_RF_ID])
    cg.add(var.set_hub(hub))
