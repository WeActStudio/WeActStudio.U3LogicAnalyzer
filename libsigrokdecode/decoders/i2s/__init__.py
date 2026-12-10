##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2012 Joel Holdsworth <uwe@hermann-uwe.de>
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
        'desc': 'Serial bus for connecting digital audio devices.',
        'longname': 'Integrated Interchip Sound',
        'doc': '''
I²S (Integrated Interchip Sound) is a serial bus for connecting digital
audio devices (usually on the same device/board).

Details:
http://www.nxp.com/acrobat_download/various/I2SBUS.pdf
http://en.wikipedia.org/wiki/I2s
''',
    },
    'zh_CN': {
        'desc': '用于连接数字音频设备的串行总线。',
        'longname': '集成电路间音频总线',
        'doc': '''
I²S（Integrated Interchip Sound）是一种用于连接数字音频设备的串行总线（通常位于同一设备或同一电路板上）。

详情：
http://www.nxp.com/acrobat_download/various/I2SBUS.pdf
http://en.wikipedia.org/wiki/I2s
''',
    },
    'de_DE': {
        'desc': 'Serienbus zum Anschluss digitaler Audiogeräte.',
        'longname': 'Integrated Interchip Sound',
        'doc': '''
I²S (Integrated Interchip Sound) ist ein Serienbus zum Anschluss digitaler Audiogeräte (üblicherweise innerhalb desselben Geräts bzw. derselben Platine).

Details:
http://www.nxp.com/acrobat_download/various/I2SBUS.pdf
http://en.wikipedia.org/wiki/I2s
''',
    },
    'ru_RU': {
        'desc': 'Последовательная шина для подключения цифровых аудиоустройств.',
        'longname': 'интегрированный межмикросхемный аудиоинтерфейс',
        'doc': '''
I²S (Integrated Interchip Sound) — последовательная шина для подключения цифровых аудиоустройств (обычно в пределах одного устройства или одной платы).

Подробности:
http://www.nxp.com/acrobat_download/various/I2SBUS.pdf
http://en.wikipedia.org/wiki/I2s
''',
    },
    'es_MX': {
        'desc': 'Bus serie para conectar dispositivos de audio digital.',
        'longname': 'audio interintegrado',
        'doc': '''
I²S (Integrated Interchip Sound) es un bus serie para conectar dispositivos de audio digital (normalmente dentro del mismo equipo o de la misma placa).

Detalles:
http://www.nxp.com/acrobat_download/various/I2SBUS.pdf
http://en.wikipedia.org/wiki/I2s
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
