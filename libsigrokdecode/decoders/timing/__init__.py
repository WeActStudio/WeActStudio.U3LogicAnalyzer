##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2014 Torsten Duwe <duwe@suse.de>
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
        'desc': 'Calculate time between edges.',
        'longname': 'Timing calculation with frequency and averaging',
        'doc': '''
Timing decoder, find the time between edges.
''',
    },
    'zh_CN': {
        'desc': '计算边沿之间的时间。',
        'longname': '带频率与求平均的时序计算',
        'doc': '''
时序解码器，用于求出边沿之间的时间。
''',
    },
    'de_DE': {
        'desc': 'Berechnet die Zeit zwischen Flanken.',
        'longname': 'Zeitberechnung mit Frequenz und Mittelung',
        'doc': '''
Timing-Decoder, ermittelt die Zeit zwischen Flanken.
''',
    },
    'ru_RU': {
        'desc': 'Вычисление времени между фронтами.',
        'longname': 'расчёт временных интервалов с частотой и усреднением',
        'doc': '''
Декодер временных интервалов: определяет время между фронтами.
''',
    },
    'es_MX': {
        'desc': 'Calcula el tiempo entre flancos.',
        'longname': 'cálculo de tiempos con frecuencia y promediado',
        'doc': '''
Decodificador de tiempos: obtiene el tiempo entre flancos.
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
