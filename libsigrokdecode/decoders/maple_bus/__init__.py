##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2017 Marcus Comstedt <marcus@mc.pp.se>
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
        'desc': 'Maple bus peripheral protocol for SEGA Dreamcast.',
        'longname': 'SEGA Maple bus',
        'doc': '''
Maple bus is serial communication protocol used by peripherals for the
SEGA Dreamcast game console.
''',
    },
    'zh_CN': {
        'desc': 'SEGA Dreamcast 的 Maple 总线外设协议。',
        'longname': 'SEGA Maple 总线',
        'doc': '''
Maple 总线是 SEGA Dreamcast 游戏机外设使用的串行通信协议。
''',
    },
    'de_DE': {
        'desc': 'Maple-Bus-Peripherieprotokoll für SEGA Dreamcast.',
        'longname': 'SEGA Maple-Bus',
        'doc': '''
Der Maple-Bus ist ein serielles Kommunikationsprotokoll, das Peripheriegeräte der Spielkonsole SEGA Dreamcast verwenden.
''',
    },
    'ru_RU': {
        'desc': 'Протокол периферийной шины Maple для SEGA Dreamcast.',
        'longname': 'шина Maple от SEGA',
        'doc': '''
Шина Maple — последовательный протокол связи, который используют периферийные устройства игровой консоли SEGA Dreamcast.
''',
    },
    'es_MX': {
        'desc': 'Protocolo de bus Maple para periféricos de SEGA Dreamcast.',
        'longname': 'bus Maple de SEGA',
        'doc': '''
El bus Maple es un protocolo de comunicación serie que utilizan los periféricos de la consola SEGA Dreamcast.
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
