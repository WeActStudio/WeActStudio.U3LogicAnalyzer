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

'''
RFFE (RF Front-End Control Interface) is a bidirectional, single-master
bus using two signals (SCLK = serial clock line, SDATA = serial data line).
'''

##
## The panel shows the module docstring and the short description of the
## Decoder class as they are, so the language has to be put into place here.
## set_language() is what the frontend calls when the user changes language;
## the module also calls it once with the language the frontend started with.
##

import os

_TEXTS = {
    'en': {
        'desc': 'Two-wire, single-master, serial bus.',
        'longname': 'RF Front-End Control Interface',
        'doc': '''RFFE (RF Front-End Control Interface) is a bidirectional, single-master
bus using two signals (SCLK = serial clock line, SDATA = serial data line).''',
    },
    'zh_CN': {
        'desc': '两线制、单主机的串行总线。',
        'longname': '射频前端控制接口',
        'doc': '''RFFE（射频前端控制接口）是一种双向、单主机总线，使用两根信号线
（SCLK 为串行时钟线，SDATA 为串行数据线）。''',
    },
    'de_DE': {
        'desc': 'Zweidraht-, Einzelmaster-, serieller Bus.',
        'longname': 'RF Front-End Control Interface',
        'doc': '''RFFE (RF Front-End Control Interface) ist ein bidirektionaler
Single-Master-Bus mit zwei Signalen (SCLK = serielle Taktleitung,
SDATA = serielle Datenleitung).''',
    },
    'es_MX': {
        'desc': 'Bus serie de dos hilos con un solo maestro.',
        'longname': 'Interfaz de control de front-end de RF',
        'doc': '''RFFE (RF Front-End Control Interface) es un bus bidireccional de un solo
maestro que usa dos señales (SCLK = línea de reloj serie, SDATA = línea de datos
serie).''',
    },
    'ru_RU': {
        'desc': 'Двухпроводная последовательная шина с одним ведущим.',
        'longname': 'RF Front-End Control Interface',
        'doc': '''RFFE (RF Front-End Control Interface) — двунаправленная шина с одним
ведущим, использующая два сигнала (SCLK — последовательная тактовая линия,
SDATA — последовательная линия данных).''',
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
