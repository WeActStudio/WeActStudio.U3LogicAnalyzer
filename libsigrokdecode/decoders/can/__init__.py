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

import os

_TEXTS = {
    'en': {
        'desc': 'Field bus protocol for distributed realtime control.',
        'longname': 'Controller Area Network',
        'doc': '''
CAN (Controller Area Network) is a field bus protocol for distributed
real-time control.

This decoder assumes that a single CAN_RX line is sampled (e.g. on
the digital output side of a CAN transceiver IC such as the Microchip
MCP-2515DM-BM).

It also has support for CAN-FD.
''',
    },
    'zh_CN': {
        'desc': '用于分布式实时控制的现场总线协议。',
        'longname': '控制器局域网',
        'doc': '''
CAN（控制器局域网）是一种用于分布式实时控制的现场总线协议。

本解码器假定采样的是单根 CAN_RX 线（例如 CAN 收发器芯片的数字输出侧，如 Microchip MCP-2515DM-BM）。

它还支持 CAN-FD。
''',
    },
    'de_DE': {
        'desc': 'Feldbusprotokoll für verteilte Echtzeitsteuerung.',
        'longname': 'Controller Area Network',
        'doc': '''
CAN (Controller Area Network) ist ein Feldbusprotokoll für verteilte Echtzeitsteuerung.

Dieser Decoder geht davon aus, dass eine einzelne CAN_RX-Leitung abgetastet wird (z. B. auf der digitalen Ausgangsseite eines CAN-Transceiver-ICs wie des Microchip MCP-2515DM-BM).

Zusätzlich wird CAN-FD unterstützt.
''',
    },
    'ru_RU': {
        'desc': 'Протокол полевой шины для распределённого управления в реальном времени.',
        'longname': 'сеть контроллеров',
        'doc': '''
CAN (Controller Area Network) — протокол полевой шины для распределённого управления в реальном времени.

Предполагается, что декодер получает одну линию CAN_RX (например, с цифрового выхода микросхемы CAN-трансивера, такой как Microchip MCP-2515DM-BM).

Также поддерживается CAN-FD.
''',
    },
    'es_MX': {
        'desc': 'Protocolo de bus de campo para control distribuido en tiempo real.',
        'longname': 'red de área de controlador',
        'doc': '''
CAN (Controller Area Network) es un protocolo de bus de campo para el control distribuido en tiempo real.

Este decodificador supone que se muestrea una única línea CAN_RX (por ejemplo, en el lado de salida digital de un CI transceptor CAN como el Microchip MCP-2515DM-BM).

También admite CAN-FD.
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
