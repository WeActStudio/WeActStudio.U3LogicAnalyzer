##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2014 Jens Steinhauser <jens.steinhauser@gmail.com>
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
        'desc': '2.4GHz RF transceiver chip.',
        'longname': 'Nordic Semiconductor nRF24L01(+)',
        'doc': '''
This decoder stacks on top of the 'spi' PD and decodes the protocol spoken
by the Nordic Semiconductor nRF24L01 and nRF24L01+ 2.4GHz transceiver chips.

Details:
http://www.nordicsemi.com/eng/Products/2.4GHz-RF/nRF24L01
http://www.nordicsemi.com/eng/Products/2.4GHz-RF/nRF24L01P
''',
    },
    'zh_CN': {
        'desc': '2.4 GHz 射频收发器芯片。',
        'doc': '''
本解码器叠加在「spi」协议解码器之上，用于解码 Nordic Semiconductor nRF24L01 与 nRF24L01+ 2.4 GHz 收发器芯片所使用的协议。

详情：
http://www.nordicsemi.com/eng/Products/2.4GHz-RF/nRF24L01
http://www.nordicsemi.com/eng/Products/2.4GHz-RF/nRF24L01P
''',
    },
    'de_DE': {
        'desc': 'HF-Transceiver-Chip für 2,4 GHz.',
        'doc': '''
Dieser Decoder arbeitet auf dem 'spi'-Protokoll-Decoder und dekodiert das Protokoll der 2,4-GHz-Transceiver-Chips nRF24L01 und nRF24L01+ von Nordic Semiconductor.

Details:
http://www.nordicsemi.com/eng/Products/2.4GHz-RF/nRF24L01
http://www.nordicsemi.com/eng/Products/2.4GHz-RF/nRF24L01P
''',
    },
    'ru_RU': {
        'desc': 'Микросхема радиочастотного трансивера 2,4 ГГц.',
        'doc': '''
Этот декодер работает поверх декодера протокола «spi» и декодирует протокол микросхем трансиверов 2,4 ГГц nRF24L01 и nRF24L01+ компании Nordic Semiconductor.

Подробности:
http://www.nordicsemi.com/eng/Products/2.4GHz-RF/nRF24L01
http://www.nordicsemi.com/eng/Products/2.4GHz-RF/nRF24L01P
''',
    },
    'es_MX': {
        'desc': 'Chip transceptor de RF de 2,4 GHz.',
        'doc': '''
Este decodificador se apila sobre el decodificador de protocolo «spi» y decodifica el protocolo que emplean los chips transceptores de 2,4 GHz nRF24L01 y nRF24L01+ de Nordic Semiconductor.

Detalles:
http://www.nordicsemi.com/eng/Products/2.4GHz-RF/nRF24L01
http://www.nordicsemi.com/eng/Products/2.4GHz-RF/nRF24L01P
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
