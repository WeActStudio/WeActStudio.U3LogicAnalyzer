##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2019 Benedikt Otto <benedikt_o@web.de>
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
        'desc': 'RC-6 infrared remote control protocol.',
        'longname': 'IR RC-6',
        'doc': '''
RC-6 is a biphase/manchester based infrared remote control protocol.
''',
    },
    'zh_CN': {
        'desc': 'RC-6 红外遥控协议。',
        'doc': '''
RC-6 是一种基于双相／曼彻斯特编码的红外遥控协议。
''',
    },
    'de_DE': {
        'desc': 'RC-6-Protokoll für Infrarotfernbedienungen.',
        'doc': '''
RC-6 ist ein auf Biphase-/Manchester-Kodierung basierendes Infrarot-Fernbedienungsprotokoll.
''',
    },
    'ru_RU': {
        'desc': 'Протокол инфракрасного дистанционного управления RC-6.',
        'doc': '''
RC-6 — протокол инфракрасного дистанционного управления на основе двухфазного (манчестерского) кодирования.
''',
    },
    'es_MX': {
        'desc': 'Protocolo de mando a distancia por infrarrojos RC-6.',
        'doc': '''
RC-6 es un protocolo de mando a distancia por infrarrojos basado en codificación bifásica/Manchester.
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
