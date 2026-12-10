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
        'desc': 'Two-wire, multi-master, serial bus.',
        'longname': 'Inter-Integrated Circuit',
        'doc': '''
I²C (Inter-Integrated Circuit) is a bidirectional, multi-master
bus using two signals (SCL = serial clock line, SDA = serial data line).
''',
    },
    'zh_CN': {
        'desc': '两线、多主、串行总线。',
        'longname': '集成电路间总线',
        'doc': '''
I²C（Inter-Integrated Circuit）是一种双向多主总线，使用两根信号线（SCL 为串行时钟线，SDA 为串行数据线）。
''',
    },
    'de_DE': {
        'desc': 'Zweidraht-Serienbus mit mehreren Mastern.',
        'longname': 'Inter-Integrated Circuit',
        'doc': '''
I²C (Inter-Integrated Circuit) ist ein bidirektionaler Bus mit mehreren Mastern, der zwei Signale nutzt (SCL = serielle Taktleitung, SDA = serielle Datenleitung).
''',
    },
    'ru_RU': {
        'desc': 'Двухпроводная последовательная шина с несколькими ведущими.',
        'longname': 'межмикросхемный интерфейс',
        'doc': '''
I²C (Inter-Integrated Circuit) — двунаправленная шина с несколькими ведущими, использующая два сигнала (SCL — линия тактового сигнала, SDA — линия данных).
''',
    },
    'es_MX': {
        'desc': 'Bus serie de dos hilos y multimáestro.',
        'longname': 'circuito interintegrado',
        'doc': '''
I²C (Inter-Integrated Circuit) es un bus bidireccional y multimáestro que utiliza dos señales (SCL = línea de reloj serie, SDA = línea de datos serie).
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
