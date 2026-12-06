"""Tree power: on/off only."""
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import switch

from .. import CONF_DAV_RF_ID, HUB_CHILD_SCHEMA, dav_rf_ns

DEPENDENCIES = ["dav_rf"]

DavRfTreeSwitch = dav_rf_ns.class_("DavRfTreeSwitch", switch.Switch, cg.Component)

CONFIG_SCHEMA = (
    switch.switch_schema(
        DavRfTreeSwitch,
        icon="mdi:pine-tree",
        default_restore_mode="RESTORE_DEFAULT_OFF",
    )
    .extend(HUB_CHILD_SCHEMA)
    .extend(cv.COMPONENT_SCHEMA)
)


async def to_code(config):
    var = await switch.new_switch(config)
    await cg.register_component(var, config)

    hub = await cg.get_variable(config[CONF_DAV_RF_ID])
    cg.add(var.set_hub(hub))
