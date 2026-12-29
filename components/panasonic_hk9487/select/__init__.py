"""送る信号のチャンネル。照明のチャンネルに合わせる。"""

import esphome.codegen as cg
from esphome.components import select
import esphome.config_validation as cv
from esphome.const import ENTITY_CATEGORY_CONFIG

from .. import CHILD_SCHEMA, CONF_PANASONIC_HK9487_ID, panasonic_hk9487_ns

DEPENDENCIES = ["panasonic_hk9487"]

HK9487ChannelSelect = panasonic_hk9487_ns.class_(
    "HK9487ChannelSelect", select.Select, cg.Component
)

CONFIG_SCHEMA = (
    select.select_schema(HK9487ChannelSelect, entity_category=ENTITY_CATEGORY_CONFIG)
    .extend(CHILD_SCHEMA)
    .extend(cv.COMPONENT_SCHEMA)
)


async def to_code(config):
    var = await select.new_select(config, options=["1", "2", "3"])
    await cg.register_component(var, config)
    await cg.register_parented(var, config[CONF_PANASONIC_HK9487_ID])
