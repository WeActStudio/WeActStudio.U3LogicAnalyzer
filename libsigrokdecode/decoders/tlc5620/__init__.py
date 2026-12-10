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
        'desc': 'Texas Instruments TLC5620 8-bit quad DAC.',
        'longname': 'Texas Instruments TLC5620',
        'doc': '''
The Texas Instruments TLC5620 is an 8-bit quad DAC.
''',
    },
    'zh_CN': {
        'desc': 'Texas Instruments TLC5620 8 位四路 DAC。',
        'doc': '''
Texas Instruments TLC5620 是一款 8 位四路 DAC。
''',
    },
    'de_DE': {
        'desc': 'Texas Instruments TLC5620, 8-Bit-Vierfach-DAC.',
        'doc': '''
Der Texas Instruments TLC5620 ist ein 8-Bit-Vierfach-DAC.
''',
    },
    'ru_RU': {
        'desc': 'Texas Instruments TLC5620, 8-битный четырёхканальный ЦАП.',
        'doc': '''
Texas Instruments TLC5620 — 8-битный четырёхканальный ЦАП.
''',
    },
    'es_MX': {
        'desc': 'Texas Instruments TLC5620, DAC cuádruple de 8 bits.',
        'doc': '''
El Texas Instruments TLC5620 es un DAC cuádruple de 8 bits.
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
