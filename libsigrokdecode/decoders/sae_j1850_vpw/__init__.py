##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2016 Anthony Symons <antus@pcmhacking.net>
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
        'desc': 'SAE J1850 Variable Pulse Width 1x and 4x.',
        'longname': 'SAE J1850 VPW.',
        'doc': '''
SAE J1850 Variable Pulse Width decoder. Decode GM VPW 1X and 4X Vehicle Bus.
''',
    },
    'zh_CN': {
        'desc': 'SAE J1850 可变脉宽 1x 与 4x。',
        'doc': '''
SAE J1850 可变脉宽解码器。可解码 GM VPW 1X 与 4X 车载总线。
''',
    },
    'de_DE': {
        'desc': 'SAE J1850 Variable Pulsweite 1x und 4x.',
        'doc': '''
Decoder für SAE J1850 mit variabler Pulsweite. Dekodiert den Fahrzeugbus GM VPW 1X und 4X.
''',
    },
    'ru_RU': {
        'desc': 'SAE J1850 с переменной шириной импульса, 1x и 4x.',
        'doc': '''
Декодер SAE J1850 с переменной шириной импульса. Декодирует автомобильную шину GM VPW 1X и 4X.
''',
    },
    'es_MX': {
        'desc': 'SAE J1850 de ancho de pulso variable 1x y 4x.',
        'doc': '''
Decodificador SAE J1850 de ancho de pulso variable. Decodifica el bus de vehículo GM VPW 1X y 4X.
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
