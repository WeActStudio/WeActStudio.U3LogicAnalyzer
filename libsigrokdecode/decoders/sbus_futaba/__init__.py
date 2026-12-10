##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2022 Gerhard Sittig <gerhard.sittig@gmx.net>
##
## This program is free software; you can redistribute it and/or modify
## it under the terms of the GNU General Public License as published by
## the Free Software Foundation; either version 2 of the License, or
## (at your option) any later version.
##
## This program is distributed in the hope that it will be useful,
## but WITHOUT ANY WARRANTY; without even the implied warranty of
## MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
## GNU General Public License for more details.
##
## You should have received a copy of the GNU General Public License
## along with this program; if not, see <http://www.gnu.org/licenses/>.
##

import os

_TEXTS = {
    'en': {
        'desc': 'Serial bus for hobby remote control by Futaba',
        'longname': 'Futaba SBUS (Serial bus)',
        'doc': '''
SBUS by Futaba, a hobby remote control protocol on top of UART.
Sometimes referred to as "Serial BUS" or S-BUS.

UART communication typically runs at 100kbps with 8e2 frame format and
inverted signals (high voltage level is logic low).

SBUS messages take 3ms to transfer, and typically repeat in intervals
of 7ms or 14ms. An SBUS message consists of 25 UART bytes, and carries
16 proportional channels with 11 bits each, and 2 digital channels
(boolean, 1 bit), and flags which represent current communication state.
Proportional channel values typically are in the 192..1792 range, but
individual implementations may differ.
''',
    },
    'zh_CN': {
        'desc': 'Futaba 模型遥控串行总线。',
        'longname': 'Futaba SBUS（串行总线）',
        'doc': '''
Futaba 的 SBUS 是一种建立在 UART 之上的模型遥控协议，有时也称「Serial BUS」或 S-BUS。

UART 通信通常为 100 kbps，帧格式 8e2，信号反相（高电平代表逻辑低）。

一条 SBUS 报文传输耗时 3 ms，通常以 7 ms 或 14 ms 的间隔重复出现。一条 SBUS 报文由 25 个 UART 字节组成，承载 16 个 11 位的比例通道、2 个数字通道（布尔值，1 位），以及表示当前通信状态的标志位。比例通道的典型取值范围为 192 至 1792，但不同实现可能不同。
''',
    },
    'de_DE': {
        'desc': 'Serienbus für Modellfernsteuerungen von Futaba.',
        'longname': 'Futaba SBUS (Serienbus)',
        'doc': '''
SBUS von Futaba ist ein Protokoll für Modellfernsteuerungen auf Basis von UART. Es wird manchmal auch als "Serial BUS" oder S-BUS bezeichnet.

Die UART-Kommunikation läuft üblicherweise mit 100 kbps im Frame-Format 8e2 und mit invertierten Signalen (hoher Pegel entspricht logisch niedrig).

Eine SBUS-Nachricht benötigt 3 ms zur Übertragung und wiederholt sich üblicherweise in Abständen von 7 ms oder 14 ms. Eine SBUS-Nachricht besteht aus 25 UART-Bytes und überträgt 16 Proportionalkanäle mit je 11 Bit, 2 Digitalkanäle (boolesch, 1 Bit) sowie Flags, die den aktuellen Kommunikationszustand angeben. Die Werte der Proportionalkanäle liegen üblicherweise im Bereich 192 bis 1792, können aber je nach Implementierung abweichen.
''',
    },
    'ru_RU': {
        'desc': 'Последовательная шина для радиоуправления моделями от Futaba.',
        'longname': 'Futaba SBUS (последовательная шина)',
        'doc': '''
SBUS от Futaba — протокол радиоуправления моделями, построенный поверх UART. Иногда его называют «Serial BUS» или S-BUS.

Обмен по UART обычно идёт на 100 кбит/с с форматом кадра 8e2 и инвертированными сигналами (высокий уровень соответствует логическому нулю).

Передача сообщения SBUS занимает 3 мс, обычно оно повторяется с интервалом 7 или 14 мс. Сообщение SBUS состоит из 25 байт UART и несёт 16 пропорциональных каналов по 11 бит, 2 цифровых канала (логические, 1 бит) и флаги текущего состояния связи. Значения пропорциональных каналов обычно лежат в диапазоне 192–1792, но в отдельных реализациях могут отличаться.
''',
    },
    'es_MX': {
        'desc': 'Bus serie para radiocontrol de aeromodelos de Futaba.',
        'longname': 'Futaba SBUS (bus serie)',
        'doc': '''
SBUS de Futaba es un protocolo de radiocontrol de aeromodelos sobre UART. A veces se le llama «Serial BUS» o S-BUS.

La comunicación UART suele funcionar a 100 kbps con formato de trama 8e2 y señales invertidas (el nivel alto corresponde a lógico bajo).

Un mensaje SBUS tarda 3 ms en transmitirse y suele repetirse en intervalos de 7 ms o 14 ms. Un mensaje SBUS consta de 25 bytes UART y transporta 16 canales proporcionales de 11 bits cada uno, 2 canales digitales (booleanos, 1 bit) y banderas que representan el estado actual de la comunicación. Los valores de los canales proporcionales suelen estar en el rango 192 a 1792, aunque pueden variar según la implementación.
''',
    },
}

from .pd import Decoder


def set_language(language=None):
    """Pick the texts for a language tag such as "zh_CN".

    Any number of languages can be in _TEXTS; a tag that is not there falls
    back to its base language and then to English, so a decoder translated
    into some languages only is never left blank.
    """
    tag = (language or 'en').replace('-', '_')

    texts = _TEXTS.get(tag)
    if texts is None:
        base = tag.split('_')[0]
        texts = next((v for k, v in _TEXTS.items()
                      if k.split('_')[0] == base), None)
    texts = texts or _TEXTS['en']

    globals()['__doc__'] = texts['doc']
    Decoder.desc = texts['desc']
    Decoder.longname = texts.get('longname') or _TEXTS['en']['longname']


set_language(os.environ.get('U3_UI_LANG'))
