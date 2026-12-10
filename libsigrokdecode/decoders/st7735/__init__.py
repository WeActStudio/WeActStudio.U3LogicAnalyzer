##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2018 Aleksander Alekseev <afiskon@gmail.com>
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
        'desc': 'Sitronix ST7735 TFT controller protocol.',
        'longname': 'Sitronix ST7735',
        'doc': '''
This decoder decodes the Sitronix ST7735 TFT controller protocol.

Details:
http://www.displayfuture.com/Display/datasheet/controller/ST7735.pdf
''',
    },
    'zh_CN': {
        'desc': 'Sitronix ST7735 TFT 控制器协议。',
        'doc': '''
本解码器用于解码 Sitronix ST7735 TFT 控制器协议。

详情：
http://www.displayfuture.com/Display/datasheet/controller/ST7735.pdf
''',
    },
    'de_DE': {
        'desc': 'Protokoll des TFT-Controllers Sitronix ST7735.',
        'doc': '''
Dieser Decoder dekodiert das Protokoll des TFT-Controllers Sitronix ST7735.

Details:
http://www.displayfuture.com/Display/datasheet/controller/ST7735.pdf
''',
    },
    'ru_RU': {
        'desc': 'Протокол TFT-контроллера Sitronix ST7735.',
        'doc': '''
Этот декодер декодирует протокол TFT-контроллера Sitronix ST7735.

Подробности:
http://www.displayfuture.com/Display/datasheet/controller/ST7735.pdf
''',
    },
    'es_MX': {
        'desc': 'Protocolo del controlador TFT Sitronix ST7735.',
        'doc': '''
Este decodificador decodifica el protocolo del controlador TFT Sitronix ST7735.

Detalles:
http://www.displayfuture.com/Display/datasheet/controller/ST7735.pdf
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
