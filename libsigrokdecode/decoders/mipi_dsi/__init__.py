##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2012 Uwe Hermann <uwe@hermann-uwe.de>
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

'''
MIPI DSI (Display Serial Interface) is a high-speed serial interface
between a host processor and a display module.

The bus carries a clock lane and one or more data lanes. Each lane switches
between a low-power (LP) mode, used for control, and a high-speed (HS) mode
used for pixel and command payloads. This decoder covers the low-power mode.
'''

##
## The panel shows the module docstring and the short description of the
## Decoder class as they are, so the language has to be put into place here.
## set_language() is what the frontend calls when the user changes language;
## the module also calls it once with the language the frontend started with.
##

import os

_TEXTS = {
    'en': {
        'desc': 'Low-power communication on the MIPI Display Serial Interface.',
        'longname': 'MIPI Display Serial Interface',
        'doc': '''MIPI DSI (Display Serial Interface) is a high-speed serial interface
between a host processor and a display module.

The bus carries a clock lane and one or more data lanes. Each lane switches
between a low-power (LP) mode, used for control, and a high-speed (HS) mode
used for pixel and command payloads. This decoder covers the low-power mode.''',
    },
    'zh_CN': {
        'desc': 'MIPI 显示串行接口的低功耗通信。',
        'longname': 'MIPI 显示串行接口',
        'doc': '''MIPI DSI（显示串行接口）是主机处理器与显示模组之间的高速串行接口。

总线上有一对时钟通道和一条或多条数据通道。每条通道在低功耗（LP）模式与
高速（HS）模式之间切换：LP 用于控制，HS 用于像素与命令负载。本解码器
处理的是低功耗模式部分。''',
    },
    'de_DE': {
        'desc': 'Kommunikation im Low-Power-Modus des MIPI Display Serial Interface.',
        'longname': 'MIPI Display Serial Interface',
        'doc': '''MIPI DSI (Display Serial Interface) ist eine schnelle serielle
Schnittstelle zwischen einem Host-Prozessor und einem Anzeigemodul.

Der Bus führt einen Takt-Lane und eine oder mehrere Daten-Lanes. Jede Lane
wechselt zwischen einem Low-Power-Modus (LP) für Steuerzwecke und einem
High-Speed-Modus (HS) für Pixel- und Kommandonutzlast. Dieser Decoder deckt den
Low-Power-Modus ab.''',
    },
    'es_MX': {
        'desc': 'Comunicación de baja potencia en la interfaz serie de pantalla MIPI.',
        'longname': 'Interfaz serie de pantalla MIPI',
        'doc': '''MIPI DSI (Display Serial Interface) es una interfaz serie de alta
velocidad entre un procesador anfitrión y un módulo de pantalla.

El bus lleva un carril de reloj y uno o más carriles de datos. Cada carril
alterna entre un modo de baja potencia (LP), usado para control, y un modo de
alta velocidad (HS) usado para píxeles y comandos. Este decodificador cubre el
modo de baja potencia.''',
    },
    'ru_RU': {
        'desc': 'Обмен в режиме пониженного энергопотребления на интерфейсе MIPI DSI.',
        'longname': 'MIPI Display Serial Interface',
        'doc': '''MIPI DSI (Display Serial Interface) — высокоскоростной последовательный
интерфейс между ведущим процессором и модулем дисплея.

На шине есть тактовая линия и одна или несколько линий данных. Каждая линия
переключается между режимом пониженного энергопотребления (LP), который
используется для управления, и высокоскоростным режимом (HS) для пикселей и
команд. Этот декодер охватывает режим LP.''',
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
