##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2019 Gerhard Sittig <gerhard.sittig@gmx.net>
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
        'desc': 'Digital MultipleX 512 (DMX512) lighting protocol.',
        'longname': 'Digital MultipleX 512',
        'doc': '''
DMX512 (Digital MultipleX 512) is a protocol based on RS485, used to control
professional lighting fixtures.
''',
    },
    'zh_CN': {
        'desc': '数字多路复用 512（DMX512）照明协议。',
        'longname': '数字多路复用 512',
        'doc': '''
DMX512（Digital MultipleX 512）是一种基于 RS485 的协议，用于控制专业灯具。
''',
    },
    'de_DE': {
        'desc': 'Lichtprotokoll Digital MultipleX 512 (DMX512).',
        'longname': 'Digital MultipleX 512',
        'doc': '''
DMX512 (Digital MultipleX 512) ist ein auf RS485 basierendes Protokoll zur Steuerung professioneller Leuchten.
''',
    },
    'ru_RU': {
        'desc': 'Протокол освещения Digital MultipleX 512 (DMX512).',
        'longname': 'Digital MultipleX 512',
        'doc': '''
DMX512 (Digital MultipleX 512) — протокол на основе RS485, используемый для управления профессиональными осветительными приборами.
''',
    },
    'es_MX': {
        'desc': 'Protocolo de iluminación Digital MultipleX 512 (DMX512).',
        'longname': 'Digital MultipleX 512',
        'doc': '''
DMX512 (Digital MultipleX 512) es un protocolo basado en RS485 que se usa para controlar luminarias profesionales.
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
