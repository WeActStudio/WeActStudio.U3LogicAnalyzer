##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2020 Jorge Solla Rubiales <jorgesolla@gmail.com>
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
        'desc': '433/868/933MHz transceiver chip.',
        'longname': 'Nordic Semiconductor nRF905',
        'doc': '''
This decoder stacks on top of the 'spi' PD and decodes the Nordic Semiconductor
NRF905 (433/868/915MHz transceiver) command/responses.
''',
    },
    'zh_CN': {
        'desc': '433/868/933 MHz 收发器芯片。',
        'doc': '''
本解码器叠加在「spi」协议解码器之上，用于解码 Nordic Semiconductor NRF905（433/868/915 MHz 收发器）的命令与响应。
''',
    },
    'de_DE': {
        'desc': 'Transceiver-Chip für 433/868/933 MHz.',
        'doc': '''
Dieser Decoder arbeitet auf dem 'spi'-Protokoll-Decoder und dekodiert Befehle und Antworten des Nordic Semiconductor NRF905 (Transceiver für 433/868/915 MHz).
''',
    },
    'ru_RU': {
        'desc': 'Микросхема трансивера 433/868/933 МГц.',
        'doc': '''
Этот декодер работает поверх декодера протокола «spi» и декодирует команды и ответы Nordic Semiconductor NRF905 (трансивер 433/868/915 МГц).
''',
    },
    'es_MX': {
        'desc': 'Chip transceptor de 433/868/933 MHz.',
        'doc': '''
Este decodificador se apila sobre el decodificador de protocolo «spi» y decodifica los comandos y respuestas del Nordic Semiconductor NRF905 (transceptor de 433/868/915 MHz).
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
