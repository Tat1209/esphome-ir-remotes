"""パナソニックの照明を、付属リモコン HK9487MM と同じ赤外線信号で操作する。"""

import esphome.codegen as cg
from esphome.components import remote_base
import esphome.config_validation as cv
from esphome.const import CONF_CHANNEL, CONF_ID

AUTO_LOAD = ["remote_base"]
DEPENDENCIES = ["remote_transmitter"]
MULTI_CONF = True

CONF_PANASONIC_HK9487_ID = "panasonic_hk9487_id"

panasonic_hk9487_ns = cg.esphome_ns.namespace("panasonic_hk9487")
PanasonicHK9487 = panasonic_hk9487_ns.class_(
    "PanasonicHK9487", cg.Component, remote_base.RemoteTransmittable
)
Command = panasonic_hk9487_ns.enum("Command")

CONFIG_SCHEMA = cv.All(
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(PanasonicHK9487),
            cv.Optional(CONF_CHANNEL, default=1): cv.int_range(min=1, max=3),
        }
    )
    .extend(remote_base.REMOTE_TRANSMITTABLE_SCHEMA)
    .extend(cv.COMPONENT_SCHEMA),
    cv.require_esphome_version(2026, 12, 0),
)

# light / button / switch / select に共通
CHILD_SCHEMA = cv.Schema(
    {cv.GenerateID(CONF_PANASONIC_HK9487_ID): cv.use_id(PanasonicHK9487)}
)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await remote_base.register_transmittable(var, config)
    remote_base.request_protocol("aeha")
    cg.add(var.set_channel(config[CONF_CHANNEL] - 1))
