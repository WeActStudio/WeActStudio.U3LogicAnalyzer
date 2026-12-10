##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2017 Joel Holdsworth <joel@airwebreathe.org.uk>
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
        'desc': 'Wideband synthesizer with integrated VCO.',
        'longname': 'Analog Devices ADF4350/1',
        'doc': '''
This decoder stacks on top of the 'spi' PD and decodes the protocol spoken
by the Analog Devices ADF4350 and ADF4351 RF synthesizer chips.

Details:
http://www.analog.com/media/en/technical-documentation/data-sheets/ADF4350.pdf
http://www.analog.com/media/en/technical-documentation/data-sheets/ADF4351.pdf
''',
    },
    'zh_CN': {
        'desc': '集成压控振荡器的宽带频率合成器。',
        'doc': '''
本解码器叠加在「spi」协议解码器之上，用于解码 Analog Devices ADF4350 与 ADF4351 射频合成器芯片所使用的协议。

详情：
http://www.analog.com/media/en/technical-documentation/data-sheets/ADF4350.pdf
http://www.analog.com/media/en/technical-documentation/data-sheets/ADF4351.pdf
''',
    },
    'de_DE': {
        'desc': 'Breitband-Synthesizer mit integriertem VCO.',
        'doc': '''
Dieser Decoder arbeitet auf dem 'spi'-Protokoll-Decoder und dekodiert das Protokoll der HF-Synthesizer-Chips Analog Devices ADF4350 und ADF4351.

Details:
http://www.analog.com/media/en/technical-documentation/data-sheets/ADF4350.pdf
http://www.analog.com/media/en/technical-documentation/data-sheets/ADF4351.pdf
''',
    },
    'ru_RU': {
        'desc': 'Широкополосный синтезатор со встроенным ГУН.',
        'doc': '''
Этот декодер работает поверх декодера протокола «spi» и декодирует протокол, который используют микросхемы радиочастотных синтезаторов Analog Devices ADF4350 и ADF4351.

Подробности:
http://www.analog.com/media/en/technical-documentation/data-sheets/ADF4350.pdf
http://www.analog.com/media/en/technical-documentation/data-sheets/ADF4351.pdf
''',
    },
    'es_MX': {
        'desc': 'Sintetizador de banda ancha con VCO integrado.',
        'doc': '''
Este decodificador se apila sobre el decodificador de protocolo «spi» y decodifica el protocolo que emplean los chips sintetizadores de RF Analog Devices ADF4350 y ADF4351.

Detalles:
http://www.analog.com/media/en/technical-documentation/data-sheets/ADF4350.pdf
http://www.analog.com/media/en/technical-documentation/data-sheets/ADF4351.pdf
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
