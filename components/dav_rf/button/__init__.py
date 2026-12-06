"""One-shot commands: fan snooze and timers, light resync, tree state flip."""
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import button

from .. import CONF_DAV_RF_ID, HUB_CHILD_SCHEMA, dav_rf_ns

DEPENDENCIES = ["dav_rf"]

CONF_COMMAND = "command"

DavRfButton = dav_rf_ns.class_("DavRfButton", button.Button)
ButtonCommand = dav_rf_ns.enum("ButtonCommand", is_class=True)

COMMANDS = {
    "snooze": ButtonCommand.SNOOZE,
    "timer_1h": ButtonCommand.TIMER_1H,
    "timer_3h": ButtonCommand.TIMER_3H,
    "timer_6h": ButtonCommand.TIMER_6H,
    "light_resync": ButtonCommand.LIGHT_RESYNC,
    "tree_flip": ButtonCommand.TREE_FLIP,
}

CONFIG_SCHEMA = (
    button.button_schema(DavRfButton)
    .extend(HUB_CHILD_SCHEMA)
    .extend(
        {
            cv.Required(CONF_COMMAND): cv.enum(COMMANDS, lower=True),
        }
    )
)


async def to_code(config):
    var = await button.new_button(config)

    hub = await cg.get_variable(config[CONF_DAV_RF_ID])
    cg.add(var.set_hub(hub))
    cg.add(var.set_command(config[CONF_COMMAND]))
