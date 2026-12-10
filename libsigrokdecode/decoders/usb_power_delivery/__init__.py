##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2015 Google, Inc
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
        'desc': 'USB Power Delivery protocol.',
        'longname': 'USB Power Delivery',
        'doc': '''
USB Power Delivery - baseband protocol decoder / checker.
''',
    },
    'zh_CN': {
        'desc': 'USB 供电（USB PD）协议。',
        'longname': 'USB 供电',
        'doc': '''
USB Power Delivery 基带协议解码器与检查工具。
''',
    },
    'de_DE': {
        'desc': 'USB Power Delivery.',
        'longname': 'USB Power Delivery',
        'doc': '''
USB Power Delivery - Decoder und Prüfwerkzeug für das Basisbandprotokoll.
''',
    },
    'ru_RU': {
        'desc': 'Протокол USB Power Delivery.',
        'longname': 'USB Power Delivery',
        'doc': '''
USB Power Delivery — декодер и средство проверки протокола основной полосы.
''',
    },
    'es_MX': {
        'desc': 'Protocolo USB Power Delivery.',
        'longname': 'USB Power Delivery',
        'doc': '''
USB Power Delivery: decodificador y comprobador del protocolo de banda base.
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
