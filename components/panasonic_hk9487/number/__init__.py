"""常夜灯の明るさ(1〜6)。普段の明るさとは別に、照明が覚えている。"""

import esphome.codegen as cg
from esphome.components import number
import esphome.config_validation as cv

from .. import CHILD_SCHEMA, CONF_PANASONIC_HK9487_ID, panasonic_hk9487_ns

DEPENDENCIES = ["panasonic_hk9487"]

HK9487NightNumber = panasonic_hk9487_ns.class_(
    "HK9487NightNumber", number.Number, cg.Component
)

CONFIG_SCHEMA = (
    number.number_schema(HK9487NightNumber)
    .extend(CHILD_SCHEMA)
    .extend(cv.COMPONENT_SCHEMA)
)


async def to_code(config):
    var = await number.new_number(config, min_value=1, max_value=6, step=1)
    await cg.register_component(var, config)
    await cg.register_parented(var, config[CONF_PANASONIC_HK9487_ID])
