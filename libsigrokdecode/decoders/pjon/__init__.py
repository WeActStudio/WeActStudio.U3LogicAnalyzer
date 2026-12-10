##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2020 Gerhard Sittig <gerhard.sittig@gmx.net>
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
        'desc': 'The PJON protocol.',
        'longname': 'PJON',
        'doc': '''
This protocol decoder interprets the PJON protocol on top of the PJDL
link layer (and potentially other link layers).
''',
    },
    'zh_CN': {
        'desc': 'PJON 协议。',
        'doc': '''
本协议解码器在 PJDL 链路层（以及可能的其他链路层）之上解析 PJON 协议。
''',
    },
    'de_DE': {
        'desc': 'Das PJON-Protokoll.',
        'doc': '''
Dieser Protokoll-Decoder interpretiert das PJON-Protokoll auf der PJDL-Verbindungsschicht (und möglicherweise weiteren Verbindungsschichten).
''',
    },
    'ru_RU': {
        'desc': 'Протокол PJON.',
        'doc': '''
Этот декодер протокола интерпретирует протокол PJON поверх канального уровня PJDL (и, возможно, других канальных уровней).
''',
    },
    'es_MX': {
        'desc': 'El protocolo PJON.',
        'doc': '''
Este decodificador de protocolo interpreta el protocolo PJON sobre la capa de enlace PJDL (y posiblemente otras capas de enlace).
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
