"""明るさと色を指定して動かす照明。常夜灯はエフェクトとして入る。"""

import esphome.codegen as cg
from esphome.components import light
from esphome.components.light.effects import (
    register_monochromatic_effect,
    validate_effects,
)
import esphome.config_validation as cv
from esphome.const import (
    CONF_DEFAULT_TRANSITION_LENGTH,
    CONF_EFFECTS,
    CONF_GAMMA_CORRECT,
    CONF_NAME,
)

from .. import CHILD_SCHEMA, CONF_PANASONIC_HK9487_ID, panasonic_hk9487_ns

DEPENDENCIES = ["panasonic_hk9487"]

NIGHT_EFFECT = "hk9487_night"

HK9487Light = panasonic_hk9487_ns.class_(
    "HK9487Light", light.LightOutput, cg.Component
)
NightEffect = panasonic_hk9487_ns.class_("NightEffect", light.LightEffect)


@register_monochromatic_effect(NIGHT_EFFECT, NightEffect, "Night Light", {})
async def night_effect_to_code(config, effect_id):
    return cg.new_Pvariable(effect_id, config[CONF_NAME])


CONFIG_SCHEMA = (
    light.light_schema(
        HK9487Light,
        light.LightType.BRIGHTNESS_ONLY,
        # 再起動しても照明は変わらないので、表示も前のまま続ける
        default_restore_mode="RESTORE_DEFAULT_OFF",
    )
    .extend(
        {
            cv.Optional(CONF_EFFECTS, default=[{NIGHT_EFFECT: {}}]): validate_effects(
                [NIGHT_EFFECT]
            ),
            # 照明が自分でなめらかに変わる。途中の値を送らないように、どちらも効かせない
            cv.Optional(
                CONF_DEFAULT_TRANSITION_LENGTH, default="0s"
            ): cv.positive_time_period_milliseconds,
            cv.Optional(CONF_GAMMA_CORRECT, default=1.0): cv.positive_float,
        }
    )
    .extend(CHILD_SCHEMA)
)


async def to_code(config):
    var = await light.new_light(config)
    await cg.register_component(var, config)
    await cg.register_parented(var, config[CONF_PANASONIC_HK9487_ID])
