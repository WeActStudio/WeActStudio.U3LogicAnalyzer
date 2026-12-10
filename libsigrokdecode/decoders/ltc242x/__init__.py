##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2020 Analog Devices Inc.
##
## This program is free software; you can redistribute it and/or modify
## it under the terms of the GNU General Public License as published by
## the Free Software Foundation; either version 3 of the License, or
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
        'desc': 'Linear Technology LTC2421/LTC2422 1-/2-channel 20-bit ADC.',
        'longname': 'Linear Technology LTC242x',
        'doc': '''
This decoder stacks on top of the 'spi' PD and decodes the
Linear Technology LTC2421/LTC2422 protocol.
''',
    },
    'zh_CN': {
        'desc': 'Linear Technology LTC2421/LTC2422 单／双通道 20 位 ADC。',
        'doc': '''
本解码器叠加在「spi」协议解码器之上，用于解码 Linear Technology LTC2421/LTC2422 协议。
''',
    },
    'de_DE': {
        'desc': 'Linear Technology LTC2421/LTC2422, 1-/2-Kanal-20-Bit-ADC.',
        'doc': '''
Dieser Decoder arbeitet auf dem 'spi'-Protokoll-Decoder und dekodiert das Protokoll des Linear Technology LTC2421/LTC2422.
''',
    },
    'ru_RU': {
        'desc': 'Linear Technology LTC2421/LTC2422, 20-битный АЦП на 1/2 канала.',
        'doc': '''
Этот декодер работает поверх декодера протокола «spi» и декодирует протокол Linear Technology LTC2421/LTC2422.
''',
    },
    'es_MX': {
        'desc': 'Linear Technology LTC2421/LTC2422, ADC de 20 bits de 1/2 canales.',
        'doc': '''
Este decodificador se apila sobre el decodificador de protocolo «spi» y decodifica el protocolo del Linear Technology LTC2421/LTC2422.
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
