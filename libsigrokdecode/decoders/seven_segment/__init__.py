##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2019 Benedikt Otto <benedikt_o@web.de>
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
        'desc': '7-segment display protocol.',
        'longname': '7-segment display',
        'doc': '''
This decoder decodes the output of a 7-segment display.
''',
    },
    'zh_CN': {
        'desc': '七段数码管显示协议。',
        'longname': '七段数码管',
        'doc': '''
本解码器用于解码七段数码管的输出。
''',
    },
    'de_DE': {
        'desc': 'Protokoll für 7-Segment-Anzeigen.',
        'longname': '7-Segment-Anzeige',
        'doc': '''
Dieser Decoder dekodiert die Ausgabe einer 7-Segment-Anzeige.
''',
    },
    'ru_RU': {
        'desc': 'Протокол семисегментного индикатора.',
        'longname': 'семисегментный индикатор',
        'doc': '''
Этот декодер декодирует выход семисегментного индикатора.
''',
    },
    'es_MX': {
        'desc': 'Protocolo de visualizador de 7 segmentos.',
        'longname': 'visualizador de 7 segmentos',
        'doc': '''
Este decodificador decodifica la salida de un visualizador de 7 segmentos.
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
