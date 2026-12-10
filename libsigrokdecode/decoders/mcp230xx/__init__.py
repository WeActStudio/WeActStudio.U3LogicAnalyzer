##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2019 Benedikt Otto <benedikt_o@web.de>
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
        'desc': 'MCP230XX 8/16-bit I²C output expanders.',
        'longname': 'Microchip MCP230XX',
        'doc': '''
This decoder stacks on top of the 'i2c' PD and decodes the Microchip
8-bit MCP23008 and 16-bit MCP23017 I²C output expander protocol.
''',
    },
    'zh_CN': {
        'desc': 'MCP230XX 8／16 位 I²C 输出扩展器。',
        'doc': '''
本解码器叠加在「i2c」协议解码器之上，用于解码 Microchip 8 位 MCP23008 与 16 位 MCP23017 I²C 输出扩展器协议。
''',
    },
    'de_DE': {
        'desc': 'I²C-Ausgangserweiterungen MCP230XX mit 8/16 Bit.',
        'doc': '''
Dieser Decoder arbeitet auf dem 'i2c'-Protokoll-Decoder und dekodiert das Protokoll der I²C-Ausgangserweiterungen Microchip MCP23008 (8 Bit) und MCP23017 (16 Bit).
''',
    },
    'ru_RU': {
        'desc': 'Расширители выходов I²C MCP230XX на 8/16 бит.',
        'doc': '''
Этот декодер работает поверх декодера протокола «i2c» и декодирует протокол расширителей выходов I²C Microchip MCP23008 (8 бит) и MCP23017 (16 бит).
''',
    },
    'es_MX': {
        'desc': 'Expansores de salida I²C MCP230XX de 8/16 bits.',
        'doc': '''
Este decodificador se apila sobre el decodificador de protocolo «i2c» y decodifica el protocolo de los expansores de salida I²C Microchip MCP23008 (8 bits) y MCP23017 (16 bits).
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
