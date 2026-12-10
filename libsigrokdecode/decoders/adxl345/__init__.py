##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2020 Analog Devices Inc.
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
## along with this program; if not, write to the Free Software
## Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301 USA
##

import os

_TEXTS = {
    'en': {
        'desc': 'Analog Devices ADXL345 3-axis accelerometer.',
        'longname': 'Analog Devices ADXL345',
        'doc': '''
This decoder stacks on top of the 'spi' PD and decodes the
Analog Devices ADXL345 protocol.
''',
    },
    'zh_CN': {
        'desc': 'Analog Devices ADXL345，三轴加速度计。',
        'doc': '''
本解码器叠加在「spi」协议解码器之上，用于解码 Analog Devices ADXL345 协议。
''',
    },
    'de_DE': {
        'desc': 'Analog Devices ADXL345, 3-Achsen-Beschleunigungssensor.',
        'doc': '''
Dieser Decoder arbeitet auf dem 'spi'-Protokoll-Decoder und dekodiert das Protokoll des Analog Devices ADXL345.
''',
    },
    'ru_RU': {
        'desc': 'Analog Devices ADXL345, трёхосевой акселерометр.',
        'doc': '''
Этот декодер работает поверх декодера протокола «spi» и декодирует протокол Analog Devices ADXL345.
''',
    },
    'es_MX': {
        'desc': 'Analog Devices ADXL345, acelerómetro de 3 ejes.',
        'doc': '''
Este decodificador se apila sobre el decodificador de protocolo «spi» y decodifica el protocolo del Analog Devices ADXL345.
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
