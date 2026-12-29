"""三菱電機のエアコンを、付属リモコン RH151 と同じ信号で操作する climate。"""

import esphome.codegen as cg
from esphome.components import climate_ir
import esphome.config_validation as cv

AUTO_LOAD = ["climate_ir"]

mitsubishi_rh151_ns = cg.esphome_ns.namespace("mitsubishi_rh151")
RH151Climate = mitsubishi_rh151_ns.class_("RH151Climate", climate_ir.ClimateIR)

CONFIG_SCHEMA = cv.All(
    climate_ir.climate_ir_with_receiver_schema(RH151Climate).extend(
        {
            # 付属リモコンに自動運転はない
            cv.Optional(climate_ir.CONF_SUPPORTS_HEAT_COOL, default=False): False,
        }
    ),
    cv.require_esphome_version(2026, 12, 0),
)


async def to_code(config):
    await climate_ir.new_climate_ir(config)
