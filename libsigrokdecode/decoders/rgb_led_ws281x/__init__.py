##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2016 Vladimir Ermakov <vooon341@gmail.com>
##
## This program is free software; you can redistribute it and/or modify
## it under the terms of the GNU General Public License as published by
## the Free Software Foundation; either version 3 of the License, or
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
        'desc': 'Decodes colors from bus pulses for single wire RGB leds like APA106, WS2811, WS2812, WS2813, SK6812, TM1829, TM1814, and TX1812.',
        'longname': 'RGB LED color decoder',
        'doc': '''
WS281x RGB LED protocol decoder.

Details:
https://cpldcpu.wordpress.com/2014/01/14/light_ws2812-library-v2-0-part-i-understanding-the-ws2812/
''',
    },
    'zh_CN': {
        'desc': '解码 APA106、WS2811、WS2812、WS2813、SK6812、TM1829、TM1814、TX1812 等单线 RGB LED 的总线脉冲颜色。',
        'longname': 'RGB LED 颜色解码器',
        'doc': '''
WS281x RGB LED 协议解码器。

详情：
https://cpldcpu.wordpress.com/2014/01/14/light_ws2812-library-v2-0-part-i-understanding-the-ws2812/
''',
    },
    'de_DE': {
        'desc': 'Dekodiert Farben aus Buspulsen für Eindraht-RGB-LEDs wie APA106, WS2811, WS2812, WS2813, SK6812, TM1829, TM1814 und TX1812.',
        'longname': 'RGB-LED-Farbdecoder',
        'doc': '''
Protokoll-Decoder für WS281x-RGB-LEDs.

Details:
https://cpldcpu.wordpress.com/2014/01/14/light_ws2812-library-v2-0-part-i-understanding-the-ws2812/
''',
    },
    'ru_RU': {
        'desc': 'Декодирование цветов из импульсов шины для однопроводных RGB-светодиодов APA106, WS2811, WS2812, WS2813, SK6812, TM1829, TM1814 и TX1812.',
        'longname': 'декодер цвета RGB-светодиодов',
        'doc': '''
Декодер протокола RGB-светодиодов WS281x.

Подробности:
https://cpldcpu.wordpress.com/2014/01/14/light_ws2812-library-v2-0-part-i-understanding-the-ws2812/
''',
    },
    'es_MX': {
        'desc': 'Decodifica los colores a partir de los pulsos del bus para LED RGB de un solo hilo como APA106, WS2811, WS2812, WS2813, SK6812, TM1829, TM1814 y TX1812.',
        'longname': 'decodificador de color LED RGB',
        'doc': '''
Decodificador de protocolo de LED RGB WS281x.

Detalles:
https://cpldcpu.wordpress.com/2014/01/14/light_ws2812-library-v2-0-part-i-understanding-the-ws2812/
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
