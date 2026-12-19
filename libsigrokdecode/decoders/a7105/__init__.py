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

'''
This decoder stacks on top of the 'spi' PD and decodes the protocol
spoken by the AMICCOM A7105 2.4GHz transceiver chips.
'''

##
## The panel shows the module docstring and the short description of the
## Decoder class as they are, so the language has to be put into place here.
## set_language() is what the frontend calls when the user changes language;
## the module also calls it once with the language the frontend started with.
##

import os

_TEXTS = {
    'en': {
        'desc': '2.4GHz FSK/GFSK transceiver with 2K ~ 500Kbps data rate.',
        'longname': 'AMICCOM A7105',
        'doc': '''This decoder stacks on top of the 'spi' PD and decodes the protocol
spoken by the AMICCOM A7105 2.4GHz transceiver chips.''',
    },
    'zh_CN': {
        'desc': '2.4GHz FSK/GFSK 收发器，数据率 2K ~ 500Kbps。',
        'longname': 'AMICCOM A7105',
        'doc': '''本解码器叠在 spi 解码器之上，解析 AMICCOM A7105 这颗
2.4GHz 收发芯片在 SPI 总线上使用的命令与寄存器访问。''',
    },
    'de_DE': {
        'desc': '2,4-GHz-FSK/GFSK-Transceiver mit 2K bis 500Kbps Datenrate.',
        'longname': 'AMICCOM A7105',
        'doc': '''Dieser Decoder setzt auf dem SPI-Decoder auf und decodiert das
Protokoll der 2,4-GHz-Transceiver-Chips AMICCOM A7105.''',
    },
    'es_MX': {
        'desc': 'Transceptor FSK/GFSK de 2,4 GHz con velocidad de 2K a 500Kbps.',
        'longname': 'AMICCOM A7105',
        'doc': '''Este decodificador se apila sobre el decodificador SPI y decodifica
el protocolo que hablan los chips transceptores AMICCOM A7105 de 2,4 GHz.''',
    },
    'ru_RU': {
        'desc': 'Трансивер FSK/GFSK 2,4 ГГц со скоростью передачи 2K ~ 500Kbps.',
        'longname': 'AMICCOM A7105',
        'doc': '''Этот декодер работает поверх декодера SPI и разбирает протокол,
которым обмениваются трансиверы AMICCOM A7105 диапазона 2,4 ГГц.''',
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
