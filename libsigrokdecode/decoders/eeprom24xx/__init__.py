##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2014 Uwe Hermann <uwe@hermann-uwe.de>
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
        'desc': '24xx series I²C EEPROM protocol.',
        'longname': '24xx I²C EEPROM',
        'doc': '''
This decoder stacks on top of the 'i2c' PD and decodes the
industry standard 24xx series serial EEPROM protocol.
''',
    },
    'zh_CN': {
        'desc': '24xx 系列 I²C EEPROM 协议。',
        'doc': '''
本解码器叠加在「i2c」协议解码器之上，用于解码业界标准的 24xx 系列串行 EEPROM 协议。
''',
    },
    'de_DE': {
        'desc': 'I²C-EEPROM-Protokoll der 24xx-Serie.',
        'doc': '''
Dieser Decoder arbeitet auf dem 'i2c'-Protokoll-Decoder und dekodiert das industrielle Standardprotokoll serieller EEPROMs der 24xx-Serie.
''',
    },
    'ru_RU': {
        'desc': 'Протокол EEPROM I²C серии 24xx.',
        'doc': '''
Этот декодер работает поверх декодера протокола «i2c» и декодирует отраслевой стандартный протокол последовательных EEPROM серии 24xx.
''',
    },
    'es_MX': {
        'desc': 'Protocolo EEPROM I²C de la serie 24xx.',
        'doc': '''
Este decodificador se apila sobre el decodificador de protocolo «i2c» y decodifica el protocolo de EEPROM serie de la serie 24xx, estándar del sector.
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
