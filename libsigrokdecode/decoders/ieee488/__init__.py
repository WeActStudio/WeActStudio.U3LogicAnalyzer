##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2019 Gerhard Sittig <gerhard.sittig@gmx.net>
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
        'desc': 'IEEE-488 General Purpose Interface Bus (GPIB/HPIB or IEC).',
        'longname': 'IEEE-488 GPIB/HPIB/IEC',
        'doc': '''
This protocol decoder can decode the GPIB (IEEE-488) protocol. Both variants
of (up to) 16 parallel lines as well as serial communication (IEC bus) are
supported in this implementation.
''',
    },
    'zh_CN': {
        'desc': 'IEEE-488 通用接口总线（GPIB/HPIB 或 IEC）。',
        'doc': '''
本协议解码器可解码 GPIB（IEEE-488）协议。本实现同时支持两种形式：最多 16 路并行线，以及串行通信（IEC 总线）。
''',
    },
    'de_DE': {
        'desc': 'IEEE-488 General Purpose Interface Bus (GPIB/HPIB oder IEC).',
        'doc': '''
Dieser Protokoll-Decoder dekodiert das GPIB-Protokoll (IEEE-488). Diese Implementierung unterstützt sowohl die Variante mit bis zu 16 parallelen Leitungen als auch die serielle Kommunikation (IEC-Bus).
''',
    },
    'ru_RU': {
        'desc': 'Шина общего назначения IEEE-488 (GPIB/HPIB или IEC).',
        'doc': '''
Этот декодер протокола декодирует протокол GPIB (IEEE-488). Данная реализация поддерживает оба варианта: до 16 параллельных линий и последовательную связь (шина IEC).
''',
    },
    'es_MX': {
        'desc': 'Bus de interfaz de propósito general IEEE-488 (GPIB/HPIB o IEC).',
        'doc': '''
Este decodificador de protocolo decodifica el protocolo GPIB (IEEE-488). Esta implementación admite tanto la variante de hasta 16 líneas paralelas como la comunicación serie (bus IEC).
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
