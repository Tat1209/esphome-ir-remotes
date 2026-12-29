"""明るさと色のボタンを押し続けるスイッチ。オンで押し、オフで離す。端に着くと自動でオフになる。"""

import esphome.codegen as cg
from esphome.components import switch
import esphome.config_validation as cv
from esphome.const import CONF_COMMAND

from .. import CHILD_SCHEMA, CONF_PANASONIC_HK9487_ID, Command, panasonic_hk9487_ns

DEPENDENCIES = ["panasonic_hk9487"]

HK9487HoldSwitch = panasonic_hk9487_ns.class_(
    "HK9487HoldSwitch", switch.Switch, cg.Component
)

COMMANDS = {
    "whiter": Command.WHITER,
    "brighter": Command.BRIGHTER,
    "warmer": Command.WARMER,
    "dimmer": Command.DIMMER,
}

CONFIG_SCHEMA = (
    switch.switch_schema(HK9487HoldSwitch, default_restore_mode="DISABLED")
    .extend({cv.Required(CONF_COMMAND): cv.enum(COMMANDS, lower=True)})
    .extend(CHILD_SCHEMA)
    .extend(cv.COMPONENT_SCHEMA)
)


async def to_code(config):
    var = await switch.new_switch(config)
    await cg.register_component(var, config)
    await cg.register_parented(var, config[CONF_PANASONIC_HK9487_ID])
    cg.add(var.set_command(config[CONF_COMMAND]))
