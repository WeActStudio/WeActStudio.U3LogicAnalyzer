##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2012 Uwe Hermann <uwe@hermann-uwe.de>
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
        'desc': 'ST STM32-specific JTAG protocol.',
        'longname': 'Joint Test Action Group / ST STM32',
        'doc': '''
This decoder stacks on top of the 'jtag' PD and decodes JTAG data specific to
the STM32 microcontroller series.

Details:
https://en.wikipedia.org/wiki/STM32
http://www.st.com/internet/com/TECHNICAL_RESOURCES/TECHNICAL_LITERATURE/REFERENCE_MANUAL/CD00171190.pdf (e.g. chapter 31.7: "JTAG debug port")
''',
    },
    'zh_CN': {
        'desc': 'ST STM32 专用 JTAG 协议。',
        'longname': '边界扫描测试接口 / ST STM32',
        'doc': '''
本解码器叠加在「jtag」协议解码器之上，用于解码 STM32 单片机系列专有的 JTAG 数据。

详情：
https://en.wikipedia.org/wiki/STM32
http://www.st.com/internet/com/TECHNICAL_RESOURCES/TECHNICAL_LITERATURE/REFERENCE_MANUAL/CD00171190.pdf（例如第 31.7 节「JTAG debug port」）
''',
    },
    'de_DE': {
        'desc': 'STM32-spezifisches JTAG-Protokoll von ST.',
        'longname': 'Joint Test Action Group / ST STM32',
        'doc': '''
Dieser Decoder arbeitet auf dem 'jtag'-Protokoll-Decoder und dekodiert die für die STM32-Mikrocontroller-Serie spezifischen JTAG-Daten.

Details:
https://en.wikipedia.org/wiki/STM32
http://www.st.com/internet/com/TECHNICAL_RESOURCES/TECHNICAL_LITERATURE/REFERENCE_MANUAL/CD00171190.pdf (z. B. Kapitel 31.7: "JTAG debug port")
''',
    },
    'ru_RU': {
        'desc': 'Протокол JTAG, специфичный для ST STM32.',
        'longname': 'Joint Test Action Group / ST STM32',
        'doc': '''
Этот декодер работает поверх декодера протокола «jtag» и декодирует данные JTAG, специфичные для серии микроконтроллеров STM32.

Подробности:
https://en.wikipedia.org/wiki/STM32
http://www.st.com/internet/com/TECHNICAL_RESOURCES/TECHNICAL_LITERATURE/REFERENCE_MANUAL/CD00171190.pdf (например, раздел 31.7 «JTAG debug port»)
''',
    },
    'es_MX': {
        'desc': 'Protocolo JTAG específico de ST STM32.',
        'longname': 'Joint Test Action Group / ST STM32',
        'doc': '''
Este decodificador se apila sobre el decodificador de protocolo «jtag» y decodifica los datos JTAG específicos de la serie de microcontroladores STM32.

Detalles:
https://en.wikipedia.org/wiki/STM32
http://www.st.com/internet/com/TECHNICAL_RESOURCES/TECHNICAL_LITERATURE/REFERENCE_MANUAL/CD00171190.pdf (por ejemplo, el capítulo 31.7: «JTAG debug port»)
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
