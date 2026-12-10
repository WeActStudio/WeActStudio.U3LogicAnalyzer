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
        'desc': 'Linear Technology LTC26x7 16-/14-/12-bit rail-to-rail DACs.',
        'longname': 'Linear Technology LTC26x7',
        'doc': '''
This decoder stacks on top of the 'i2c' PD and decodes the
Linear Technology LTC2607/LTC2617/LTC2627 protocol.
''',
    },
    'zh_CN': {
        'desc': 'Linear Technology LTC26x7 16／14／12 位满幅 DAC。',
        'doc': '''
本解码器叠加在「i2c」协议解码器之上，用于解码 Linear Technology LTC2607/LTC2617/LTC2627 协议。
''',
    },
    'de_DE': {
        'desc': 'Linear Technology LTC26x7, 16-/14-/12-Bit-Rail-to-Rail-DACs.',
        'doc': '''
Dieser Decoder arbeitet auf dem 'i2c'-Protokoll-Decoder und dekodiert das Protokoll des Linear Technology LTC2607/LTC2617/LTC2627.
''',
    },
    'ru_RU': {
        'desc': 'Linear Technology LTC26x7, 16/14/12-битные ЦАП с размахом до питания.',
        'doc': '''
Этот декодер работает поверх декодера протокола «i2c» и декодирует протокол Linear Technology LTC2607/LTC2617/LTC2627.
''',
    },
    'es_MX': {
        'desc': 'Linear Technology LTC26x7, DAC rail-to-rail de 16/14/12 bits.',
        'doc': '''
Este decodificador se apila sobre el decodificador de protocolo «i2c» y decodifica el protocolo del Linear Technology LTC2607/LTC2617/LTC2627.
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
