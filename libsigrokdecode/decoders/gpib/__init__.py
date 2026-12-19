##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2016 Rudolf Reuter <reuterru@arcor.de>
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
This protocol decoder can decode the GPIB (IEEE-488) protocol.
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
        'desc': 'IEEE-488 General Purpose Interface Bus (GPIB / HPIB).',
        'longname': 'General Purpose Interface Bus',
        'doc': 'This protocol decoder can decode the GPIB (IEEE-488) protocol.',
    },
    'zh_CN': {
        'desc': 'IEEE-488 通用接口总线（GPIB / HPIB）。',
        'longname': '通用接口总线',
        'doc': '''本协议解码器可以解析 GPIB（IEEE-488）协议。

GPIB 是仪器仪表领域经典的并行总线，由 8 位双向数据线、若干控制线与
三线握手信号组成。''',
    },
    'de_DE': {
        'desc': 'IEEE-488 General Purpose Interface Bus (GPIB / HPIB).',
        'longname': 'General Purpose Interface Bus',
        'doc': 'Dieser Protokolldecoder kann das GPIB-Protokoll (IEEE-488) decodieren.',
    },
    'es_MX': {
        'desc': 'Bus de interfaz de propósito general IEEE-488 (GPIB / HPIB).',
        'longname': 'Bus de interfaz de propósito general',
        'doc': '''Este decodificador de protocolo puede decodificar el protocolo GPIB
(IEEE-488).''',
    },
    'ru_RU': {
        'desc': 'Шина общего назначения IEEE-488 (GPIB / HPIB).',
        'longname': 'General Purpose Interface Bus',
        'doc': 'Этот декодер протокола разбирает протокол GPIB (IEEE-488).',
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
