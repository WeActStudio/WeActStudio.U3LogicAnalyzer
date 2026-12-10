##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2015 Karl Palsson <karlp@tweak.net.au>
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
        'desc': 'IEEE 802.15.4 2.4 GHz RF tranceiver chip.',
        'longname': 'Microchip MRF24J40',
        'doc': '''
This decoder stacks on top of the 'spi' PD and decodes Microchip MRF24J40
IEEE 802.15.4 2.4 GHz RF tranceiver commands and data.
''',
    },
    'zh_CN': {
        'desc': 'IEEE 802.15.4 2.4 GHz 射频收发器芯片。',
        'doc': '''
本解码器叠加在「spi」协议解码器之上，用于解码 Microchip MRF24J40 IEEE 802.15.4 2.4 GHz 射频收发器的命令与数据。
''',
    },
    'de_DE': {
        'desc': 'IEEE-802.15.4-HF-Transceiver-Chip für 2,4 GHz.',
        'doc': '''
Dieser Decoder arbeitet auf dem 'spi'-Protokoll-Decoder und dekodiert Befehle und Daten des HF-Transceivers Microchip MRF24J40 nach IEEE 802.15.4 für 2,4 GHz.
''',
    },
    'ru_RU': {
        'desc': 'Микросхема радиочастотного трансивера IEEE 802.15.4, 2,4 ГГц.',
        'doc': '''
Этот декодер работает поверх декодера протокола «spi» и декодирует команды и данные радиочастотного трансивера Microchip MRF24J40 (IEEE 802.15.4, 2,4 ГГц).
''',
    },
    'es_MX': {
        'desc': 'Chip transceptor de RF IEEE 802.15.4 de 2,4 GHz.',
        'doc': '''
Este decodificador se apila sobre el decodificador de protocolo «spi» y decodifica los comandos y datos del transceptor de RF Microchip MRF24J40 (IEEE 802.15.4, 2,4 GHz).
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
