##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2019 Marco Geisler <m-sigrok@mageis.de>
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
        'desc': 'Low-power sub-1GHz RF transceiver chip.',
        'longname': 'Texas Instruments CC1101',
        'doc': '''
This decoder stacks on top of the 'spi' PD and decodes the protocol spoken
by the Texas Instruments low-power sub-1GHz RF transceiver chips.

Details:
http://www.ti.com/lit/ds/symlink/cc1101.pdf
''',
    },
    'zh_CN': {
        'desc': '低功耗 1 GHz 以下射频收发器芯片。',
        'doc': '''
本解码器叠加在「spi」协议解码器之上，用于解码 Texas Instruments 低功耗 1 GHz 以下射频收发器芯片所使用的协议。

详情：
http://www.ti.com/lit/ds/symlink/cc1101.pdf
''',
    },
    'de_DE': {
        'desc': 'Stromsparender Sub-1-GHz-HF-Transceiver-Chip.',
        'doc': '''
Dieser Decoder arbeitet auf dem 'spi'-Protokoll-Decoder und dekodiert das Protokoll der stromsparenden Sub-1-GHz-HF-Transceiver-Chips von Texas Instruments.

Details:
http://www.ti.com/lit/ds/symlink/cc1101.pdf
''',
    },
    'ru_RU': {
        'desc': 'Микросхема маломощного радиочастотного трансивера ниже 1 ГГц.',
        'doc': '''
Этот декодер работает поверх декодера протокола «spi» и декодирует протокол маломощных радиочастотных трансиверов диапазона ниже 1 ГГц производства Texas Instruments.

Подробности:
http://www.ti.com/lit/ds/symlink/cc1101.pdf
''',
    },
    'es_MX': {
        'desc': 'Chip transceptor de RF de bajo consumo por debajo de 1 GHz.',
        'doc': '''
Este decodificador se apila sobre el decodificador de protocolo «spi» y decodifica el protocolo que emplean los chips transceptores de RF de bajo consumo por debajo de 1 GHz de Texas Instruments.

Detalles:
http://www.ti.com/lit/ds/symlink/cc1101.pdf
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
