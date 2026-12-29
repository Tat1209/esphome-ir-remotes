"""付属リモコンと同じボタン。1回押す。"""

import esphome.codegen as cg
from esphome.components import button
import esphome.config_validation as cv
from esphome.const import CONF_COMMAND

from .. import CHILD_SCHEMA, CONF_PANASONIC_HK9487_ID, Command, panasonic_hk9487_ns

DEPENDENCIES = ["panasonic_hk9487"]

HK9487Button = panasonic_hk9487_ns.class_("HK9487Button", button.Button)

RESYNC = "resync"  # リモコンにはない。表示と実物がずれたときに合わせ直す
COMMANDS = {
    "turn_on": Command.ON,
    "turn_off": Command.OFF,
    "whiter": Command.WHITER,
    "brighter": Command.BRIGHTER,
    "warmer": Command.WARMER,
    "dimmer": Command.DIMMER,
    "full": Command.FULL,
    "night": Command.NIGHT,
    "sleep_timer": Command.SLEEP_TIMER,
    "set_channel": Command.SET_CHANNEL,
}

CONFIG_SCHEMA = (
    button.button_schema(HK9487Button)
    .extend({cv.Required(CONF_COMMAND): cv.one_of(*COMMANDS, RESYNC, lower=True)})
    .extend(CHILD_SCHEMA)
)


async def to_code(config):
    var = await button.new_button(config)
    await cg.register_parented(var, config[CONF_PANASONIC_HK9487_ID])
    if (command := config[CONF_COMMAND]) != RESYNC:
        cg.add(var.set_command(COMMANDS[command]))
