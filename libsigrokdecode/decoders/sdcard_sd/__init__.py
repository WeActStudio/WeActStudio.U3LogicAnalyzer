##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2015 Uwe Hermann <uwe@hermann-uwe.de>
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
        'desc': 'Secure Digital card (SD mode) low-level protocol.',
        'longname': 'Secure Digital card (SD mode)',
        'doc': '''
SD card (SD mode) low-level protocol decoder.
''',
    },
    'zh_CN': {
        'desc': '安全数字卡（SD 模式）底层协议。',
        'longname': '安全数字卡（SD 模式）',
        'doc': '''
SD 卡（SD 模式）底层协议解码器。
''',
    },
    'de_DE': {
        'desc': 'Sicherheits-Digitalkarte (SD-Modus), Protokoll auf niedriger Ebene.',
        'longname': 'Secure-Digital-Karte (SD-Modus)',
        'doc': '''
Protokoll-Decoder für die untere Protokollebene von SD-Karten (SD-Modus).
''',
    },
    'ru_RU': {
        'desc': 'Карта Secure Digital (режим SD), низкоуровневый протокол.',
        'longname': 'карта Secure Digital (режим SD)',
        'doc': '''
Декодер низкоуровневого протокола SD-карт (режим SD).
''',
    },
    'es_MX': {
        'desc': 'Tarjeta Secure Digital (modo SD), protocolo de bajo nivel.',
        'longname': 'tarjeta Secure Digital (modo SD)',
        'doc': '''
Decodificador del protocolo de bajo nivel de las tarjetas SD (modo SD).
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
