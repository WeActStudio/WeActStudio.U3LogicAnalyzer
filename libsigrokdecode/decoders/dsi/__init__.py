##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2015 Jeremy Swanson <jeremy@rakocontrols.com>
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
## along with this program.  If not, see <http://www.gnu.org/licenses/>.
##

import os

_TEXTS = {
    'en': {
        'desc': 'Digital Serial Interface (DSI) lighting protocol.',
        'longname': 'Digital Serial Interface',
        'doc': '''
DSI is a biphase/manchester based lighting control protocol.
''',
    },
    'zh_CN': {
        'desc': '数字串行接口（DSI）照明协议。',
        'longname': '数字串行接口',
        'doc': '''
DSI 是一种基于双相／曼彻斯特编码的照明控制协议。
''',
    },
    'de_DE': {
        'desc': 'Digital Serial Interface (DSI), ein Lichtsteuerprotokoll.',
        'longname': 'Digital Serial Interface',
        'doc': '''
DSI ist ein auf Biphase-/Manchester-Kodierung basierendes Lichtsteuerprotokoll.
''',
    },
    'ru_RU': {
        'desc': 'Протокол освещения Digital Serial Interface (DSI).',
        'longname': 'цифровой последовательный интерфейс',
        'doc': '''
DSI — протокол управления освещением на основе двухфазного кодирования (Манчестер).
''',
    },
    'es_MX': {
        'desc': 'Protocolo de iluminación Digital Serial Interface (DSI).',
        'longname': 'interfaz serie digital',
        'doc': '''
DSI es un protocolo de control de iluminación basado en codificación bifásica/Manchester.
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
