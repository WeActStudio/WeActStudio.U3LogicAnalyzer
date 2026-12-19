##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2014 Bart de Waal <bart@waalamo.com>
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
This decoder stacks on top of the 'uart' PD and decodes UFCS, the
Universal Fast Charging Specification for mobile devices in China
(T/TAF 083-2021).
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
        'desc': 'Universal fast charging specification for mobile devices (T/TAF 083-2021).',
        'longname': 'Universal Fast Charging Specification',
        'doc': '''This decoder stacks on top of the 'uart' PD and decodes UFCS, the
Universal Fast Charging Specification for mobile devices in China
(T/TAF 083-2021).''',
    },
    'zh_CN': {
        'desc': '移动设备通用快速充电规范（T/TAF 083-2021）。',
        'longname': '通用快速充电规范',
        'doc': '''本解码器叠在 uart 解码器之上，解析 UFCS（通用快速充电规范），
即国内移动设备使用的快充协议（T/TAF 083-2021）。''',
    },
    'de_DE': {
        'desc': 'Universelle Schnellladespezifikation für Mobilgeräte (T/TAF 083-2021).',
        'longname': 'Universal Fast Charging Specification',
        'doc': '''Dieser Decoder setzt auf dem UART-Decoder auf und decodiert UFCS, die
Universal Fast Charging Specification für Mobilgeräte in China (T/TAF 083-2021).''',
    },
    'es_MX': {
        'desc': 'Especificación universal de carga rápida para dispositivos móviles (T/TAF 083-2021).',
        'longname': 'Especificación universal de carga rápida',
        'doc': '''Este decodificador se apila sobre el decodificador UART y decodifica
UFCS, la especificación universal de carga rápida para dispositivos móviles en
China (T/TAF 083-2021).''',
    },
    'ru_RU': {
        'desc': 'Универсальная спецификация быстрой зарядки мобильных устройств (T/TAF 083-2021).',
        'longname': 'Universal Fast Charging Specification',
        'doc': '''Этот декодер работает поверх декодера UART и разбирает UFCS —
универсальную спецификацию быстрой зарядки мобильных устройств в Китае
(T/TAF 083-2021).''',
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
