##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2014 alberink <alberink@stampfini.org>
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
        'desc': 'Texas Instruments TCA6408A 8-bit I²C I/O expander.',
        'longname': 'Texas Instruments TCA6408A',
        'doc': '''
This decoder stacks on top of the 'i2c' PD and decodes the Texas Instruments
TCA6408A 8-bit I²C I/O expander protocol.
''',
    },
    'zh_CN': {
        'desc': 'Texas Instruments TCA6408A 8 位 I²C I/O 扩展器。',
        'doc': '''
本解码器叠加在「i2c」协议解码器之上，用于解码 Texas Instruments TCA6408A 8 位 I²C I/O 扩展器协议。
''',
    },
    'de_DE': {
        'desc': '8-Bit-I²C-I/O-Erweiterung Texas Instruments TCA6408A.',
        'doc': '''
Dieser Decoder arbeitet auf dem 'i2c'-Protokoll-Decoder und dekodiert das Protokoll der 8-Bit-I²C-I/O-Erweiterung Texas Instruments TCA6408A.
''',
    },
    'ru_RU': {
        'desc': 'Расширитель ввода-вывода I²C Texas Instruments TCA6408A (8 бит).',
        'doc': '''
Этот декодер работает поверх декодера протокола «i2c» и декодирует протокол 8-битного расширителя ввода-вывода I²C Texas Instruments TCA6408A.
''',
    },
    'es_MX': {
        'desc': 'Expansor de E/S I²C Texas Instruments TCA6408A de 8 bits.',
        'doc': '''
Este decodificador se apila sobre el decodificador de protocolo «i2c» y decodifica el protocolo del expansor de E/S I²C Texas Instruments TCA6408A de 8 bits.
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
