"""アイリスオーヤマのサーキュレーター扇風機を、付属リモコンと同じ信号で操作する fan。"""

import esphome.codegen as cg
from esphome.components import fan, remote_base
import esphome.config_validation as cv

AUTO_LOAD = ["remote_base"]
DEPENDENCIES = ["remote_transmitter"]

iris_dc15tec_ns = cg.esphome_ns.namespace("iris_dc15tec")
DC15TECFan = iris_dc15tec_ns.class_(
    "DC15TECFan",
    fan.Fan,
    cg.Component,
    remote_base.RemoteTransmittable,
    remote_base.RemoteReceiverListener,
)

CONFIG_SCHEMA = cv.All(
    # 状態は、風量などと一緒に部品が自分で保存する
    fan.fan_schema(DC15TECFan, default_restore_mode="NO_RESTORE")
    .extend(
        {
            cv.Optional(remote_base.CONF_RECEIVER_ID): cv.use_id(
                remote_base.RemoteReceiverBase
            ),
        }
    )
    .extend(remote_base.REMOTE_TRANSMITTABLE_SCHEMA)
    .extend(cv.COMPONENT_SCHEMA),
    cv.require_esphome_version(2026, 12, 0),
)


async def to_code(config):
    var = await fan.new_fan(config)
    await cg.register_component(var, config)
    await remote_base.register_transmittable(var, config)
    remote_base.request_protocol("nec")
    if remote_base.CONF_RECEIVER_ID in config:
        await remote_base.register_listener(var, config)
    fan.set_preset_modes(var, ["おやすみ", "リズム"])
