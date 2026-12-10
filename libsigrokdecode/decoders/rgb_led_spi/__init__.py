##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2014 Matt Ranostay <mranostay@gmail.com>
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
        'desc': 'RGB LED string protocol (RGB values clocked over SPI).',
        'longname': 'RGB LED string decoder (SPI)',
        'doc': '''
This decoder stacks on top of the 'spi' PD and decodes generic RGB LED string
values that are clocked over SPI in RGB values.
''',
    },
    'zh_CN': {
        'desc': 'RGB LED 灯串协议（通过 SPI 时钟输出的 RGB 值）。',
        'longname': 'RGB LED 灯串解码器（SPI）',
        'doc': '''
本解码器叠加在「spi」协议解码器之上，用于解码通过 SPI 以 RGB 值形式时钟输出的通用 RGB LED 灯串数据。
''',
    },
    'de_DE': {
        'desc': 'RGB-LED-Kettenprotokoll (über SPI getaktete RGB-Werte).',
        'longname': 'RGB-LED-Ketten-Decoder (SPI)',
        'doc': '''
Dieser Decoder arbeitet auf dem 'spi'-Protokoll-Decoder und dekodiert die RGB-Werte allgemeiner RGB-LED-Ketten, die über SPI als RGB-Werte getaktet werden.
''',
    },
    'ru_RU': {
        'desc': 'Протокол светодиодной ленты RGB (значения RGB, тактируемые по SPI).',
        'longname': 'декодер светодиодной ленты RGB (SPI)',
        'doc': '''
Этот декодер работает поверх декодера протокола «spi» и декодирует данные универсальных светодиодных лент RGB, значения RGB которых тактируются по SPI.
''',
    },
    'es_MX': {
        'desc': 'Protocolo de tira LED RGB (valores RGB sincronizados por SPI).',
        'longname': 'decodificador de tira LED RGB (SPI)',
        'doc': '''
Este decodificador se apila sobre el decodificador de protocolo «spi» y decodifica los valores de las tiras LED RGB genéricas que se sincronizan por SPI como valores RGB.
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
