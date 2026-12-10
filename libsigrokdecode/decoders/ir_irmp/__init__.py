##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2019 Rene Staffen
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
        'desc': 'IRMP infrared remote control multi protocol.',
        'longname': 'IR IRMP',
        'doc': '''
IRMP is a multi protocol infrared remote protocol decoder. See
https://www.mikrocontroller.net/articles/IRMP for details.
''',
    },
    'zh_CN': {
        'desc': 'IRMP 红外遥控多协议。',
        'doc': '''
IRMP 是一种多协议红外遥控协议解码器。详情参见 https://www.mikrocontroller.net/articles/IRMP。
''',
    },
    'de_DE': {
        'desc': 'IRMP, Mehrprotokoll-Infrarotfernbedienung.',
        'doc': '''
IRMP ist ein Decoder für mehrere Infrarot-Fernbedienungsprotokolle. Details unter https://www.mikrocontroller.net/articles/IRMP.
''',
    },
    'ru_RU': {
        'desc': 'IRMP — мультипротокол инфракрасного дистанционного управления.',
        'doc': '''
IRMP — декодер нескольких протоколов инфракрасного дистанционного управления. Подробности: https://www.mikrocontroller.net/articles/IRMP.
''',
    },
    'es_MX': {
        'desc': 'IRMP, multiprotocolo de mando a distancia por infrarrojos.',
        'doc': '''
IRMP es un decodificador de varios protocolos de mando a distancia por infrarrojos. Para más detalles, véase https://www.mikrocontroller.net/articles/IRMP.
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
