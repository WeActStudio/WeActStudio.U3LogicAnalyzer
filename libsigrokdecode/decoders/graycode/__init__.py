##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2017 Christoph Rackwitz <christoph.rackwitz@rwth-aachen.de>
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
        'desc': 'Accumulate rotary encoder increments, provide statistics.',
        'longname': 'Gray code and rotary encoder',
        'doc': '''
Gray code and rotary encoder protocol.
''',
    },
    'zh_CN': {
        'desc': '累计旋转编码器的增量并提供统计。',
        'longname': '格雷码与旋转编码器',
        'doc': '''
格雷码与旋转编码器协议。
''',
    },
    'de_DE': {
        'desc': 'Summiert die Schritte eines Drehgebers und liefert Statistiken.',
        'longname': 'Gray-Code und Drehgeber',
        'doc': '''
Gray-Code und Protokoll für Drehgeber.
''',
    },
    'ru_RU': {
        'desc': 'Накопление приращений поворотного энкодера со статистикой.',
        'longname': 'код Грея и поворотный энкодер',
        'doc': '''
Код Грея и протокол поворотного энкодера.
''',
    },
    'es_MX': {
        'desc': 'Acumula los incrementos de un codificador rotatorio y ofrece estadísticas.',
        'longname': 'código Gray y codificador rotatorio',
        'doc': '''
Código Gray y protocolo de codificador rotatorio.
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
