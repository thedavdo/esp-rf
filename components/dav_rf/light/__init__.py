"""Fan light: on/off, nine brightness levels, three color temperatures."""
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import light
from esphome.const import CONF_OUTPUT_ID

from .. import CONF_DAV_RF_ID, HUB_CHILD_SCHEMA, dav_rf_ns

DEPENDENCIES = ["dav_rf"]

DavRfLight = dav_rf_ns.class_("DavRfLight", light.LightOutput, cg.Component)

if hasattr(light, "light_schema"):
    _BASE_SCHEMA = light.light_schema(DavRfLight, light.LightType.BRIGHTNESS_ONLY)
else:  # older ESPHome
    _BASE_SCHEMA = light.BRIGHTNESS_ONLY_LIGHT_SCHEMA.extend(
        {cv.GenerateID(CONF_OUTPUT_ID): cv.declare_id(DavRfLight)}
    )

CONFIG_SCHEMA = _BASE_SCHEMA.extend(HUB_CHILD_SCHEMA).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_OUTPUT_ID])
    await cg.register_component(var, config)
    await light.register_light(var, config)

    hub = await cg.get_variable(config[CONF_DAV_RF_ID])
    cg.add(var.set_hub(hub))
