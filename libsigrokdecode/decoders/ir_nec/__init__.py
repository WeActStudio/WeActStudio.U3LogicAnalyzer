##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2014 Gump Yang <gump.yang@gmail.com>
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
        'desc': 'NEC infrared remote control protocol.',
        'longname': 'IR NEC',
        'doc': '''
NEC is a pulse-distance based infrared remote control protocol.
See https://www.sbprojects.net/knowledge/ir/nec.php for a description.
''',
    },
    'zh_CN': {
        'desc': 'NEC 红外遥控协议。',
        'doc': '''
NEC 是一种基于脉冲距离编码的红外遥控协议。协议说明参见 https://www.sbprojects.net/knowledge/ir/nec.php。
''',
    },
    'de_DE': {
        'desc': 'NEC-Protokoll für Infrarotfernbedienungen.',
        'doc': '''
NEC ist ein auf Pulsabstandskodierung basierendes Infrarot-Fernbedienungsprotokoll. Eine Beschreibung findet sich unter https://www.sbprojects.net/knowledge/ir/nec.php.
''',
    },
    'ru_RU': {
        'desc': 'Протокол инфракрасного дистанционного управления NEC.',
        'doc': '''
NEC — протокол инфракрасного дистанционного управления на основе кодирования расстоянием между импульсами. Описание см. на https://www.sbprojects.net/knowledge/ir/nec.php.
''',
    },
    'es_MX': {
        'desc': 'Protocolo de mando a distancia por infrarrojos NEC.',
        'doc': '''
NEC es un protocolo de mando a distancia por infrarrojos basado en la codificación por distancia entre pulsos. Puede verse una descripción en https://www.sbprojects.net/knowledge/ir/nec.php.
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
