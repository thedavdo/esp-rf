"""dav_rf: radio bridge for a wurzee DY1153 ceiling fan and a Polygroup tree.

The hub owns the radio link (through remote_transmitter / remote_receiver)
and the protocol. The fan, light, switch and button platforms in the
sub-folders are thin entities that talk to the hub.
"""
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import remote_base
from esphome.const import CONF_ID

CODEOWNERS = ["@thedavdo"]
DEPENDENCIES = ["remote_transmitter", "remote_receiver"]

CONF_DAV_RF_ID = "dav_rf_id"
CONF_TRANSMITTER_ID = "transmitter_id"
CONF_RECEIVER_ID = remote_base.CONF_RECEIVER_ID  # "receiver_id"

dav_rf_ns = cg.esphome_ns.namespace("dav_rf")
DavRfHub = dav_rf_ns.class_(
    "DavRfHub", cg.Component, remote_base.RemoteReceiverListener
)

# Schema fragment every platform extends to find the hub.
HUB_CHILD_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_DAV_RF_ID): cv.use_id(DavRfHub),
    }
)

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(DavRfHub),
        cv.GenerateID(CONF_TRANSMITTER_ID): cv.use_id(
            remote_base.RemoteTransmitterBase
        ),
        cv.GenerateID(CONF_RECEIVER_ID): cv.use_id(remote_base.RemoteReceiverBase),
    }
).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)

    transmitter = await cg.get_variable(config[CONF_TRANSMITTER_ID])
    cg.add(var.set_transmitter(transmitter))

    # Registering through remote_base (not by calling register_listener
    # directly) lets ESPHome 2026.10+ count a listener slot for the hub.
    await remote_base.register_listener(var, config)
