##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2019 Uli Huber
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
        'desc': 'Serial protocol for galvanometer positioning in laser systems',
        'longname': 'XY2-100(E) and XY-200(E) galvanometer protocol',
        'doc': '''
XY2-100 is a serial bus for connecting galvo systems to controllers

Details:

http://www.newson.be/doc.php?id=XY2-100
''',
    },
    'zh_CN': {
        'desc': '激光系统中用于振镜定位的串行协议。',
        'longname': 'XY2-100(E) 与 XY-200(E) 振镜协议',
        'doc': '''
XY2-100 是一种用于把振镜系统连接到控制器的串行总线。

详情：

http://www.newson.be/doc.php?id=XY2-100
''',
    },
    'de_DE': {
        'desc': 'Serielles Protokoll zur Galvanometer-Positionierung in Lasersystemen.',
        'longname': 'XY2-100(E)- und XY-200(E)-Galvanometerprotokoll',
        'doc': '''
XY2-100 ist ein Serienbus zum Anschluss von Galvanometersystemen an Steuerungen.

Details:

http://www.newson.be/doc.php?id=XY2-100
''',
    },
    'ru_RU': {
        'desc': 'Последовательный протокол позиционирования гальванометров в лазерных системах.',
        'longname': 'протокол гальванометров XY2-100(E) и XY-200(E)',
        'doc': '''
XY2-100 — последовательная шина для подключения гальванометрических систем к контроллерам.

Подробности:

http://www.newson.be/doc.php?id=XY2-100
''',
    },
    'es_MX': {
        'desc': 'Protocolo serie para el posicionamiento de galvanómetros en sistemas láser.',
        'longname': 'protocolo de galvanómetros XY2-100(E) y XY-200(E)',
        'doc': '''
XY2-100 es un bus serie para conectar sistemas de galvanómetros a controladores.

Detalles:

http://www.newson.be/doc.php?id=XY2-100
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
