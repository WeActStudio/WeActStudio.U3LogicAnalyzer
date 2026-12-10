##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2015 Paul Evans <leonerd@leonerd.org.uk>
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
        'desc': 'Maxim MAX72xx series 8-digit LED display driver',
        'longname': 'Maxim MAX7219/MAX7221',
        'doc': '''
This decoder stacks on top of the 'spi' PD and decodes the Maxim MAX7219
and MAX7221 LED matrix driver protocol.
''',
    },
    'zh_CN': {
        'desc': 'Maxim MAX72xx 系列 8 位 LED 显示驱动器。',
        'doc': '''
本解码器叠加在「spi」协议解码器之上，用于解码 Maxim MAX7219 与 MAX7221 LED 点阵驱动协议。
''',
    },
    'de_DE': {
        'desc': 'LED-Anzeigetreiber der Serie Maxim MAX72xx (8 Stellen).',
        'doc': '''
Dieser Decoder arbeitet auf dem 'spi'-Protokoll-Decoder und dekodiert das Protokoll der LED-Matrix-Treiber Maxim MAX7219 und MAX7221.
''',
    },
    'ru_RU': {
        'desc': 'Драйвер 8-разрядного светодиодного индикатора Maxim MAX72xx.',
        'doc': '''
Этот декодер работает поверх декодера протокола «spi» и декодирует протокол драйверов светодиодных матриц Maxim MAX7219 и MAX7221.
''',
    },
    'es_MX': {
        'desc': 'Controlador de visualizador LED de 8 dígitos de la serie Maxim MAX72xx.',
        'doc': '''
Este decodificador se apila sobre el decodificador de protocolo «spi» y decodifica el protocolo de los controladores de matriz LED Maxim MAX7219 y MAX7221.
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
