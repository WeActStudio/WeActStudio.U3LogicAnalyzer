##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2015 Karl Palsson <karlp@tweak.net.au>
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
        'desc': 'Bidirectional optical mouse sensor protocol.',
        'longname': 'Avago ADNS-5020',
        'doc': '''
This decoder stacks on top of the 'spi' PD and decodes ADNS-5020 optical mouse
sensor commands and data.

Use MOSI for the SDIO shared line.
''',
    },
    'zh_CN': {
        'desc': '双向光学鼠标传感器协议。',
        'doc': '''
本解码器叠加在「spi」协议解码器之上，用于解码 ADNS-5020 光学鼠标传感器的命令与数据。

SDIO 共享线请接到 MOSI。
''',
    },
    'de_DE': {
        'desc': 'Protokoll für bidirektionale optische Maussensoren.',
        'doc': '''
Dieser Decoder arbeitet auf dem 'spi'-Protokoll-Decoder und dekodiert Befehle und Daten des optischen Maussensors ADNS-5020.

Für die gemeinsam genutzte SDIO-Leitung ist MOSI zu verwenden.
''',
    },
    'ru_RU': {
        'desc': 'Протокол двунаправленного оптического датчика мыши.',
        'doc': '''
Этот декодер работает поверх декодера протокола «spi» и декодирует команды и данные оптического датчика мыши ADNS-5020.

Для общей линии SDIO следует использовать MOSI.
''',
    },
    'es_MX': {
        'desc': 'Protocolo del sensor óptico bidireccional de ratón.',
        'doc': '''
Este decodificador se apila sobre el decodificador de protocolo «spi» y decodifica los comandos y los datos del sensor óptico de ratón ADNS-5020.

Para la línea compartida SDIO hay que usar MOSI.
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
