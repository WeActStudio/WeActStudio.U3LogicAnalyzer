##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2015 Petteri Aimonen <jpa@sigrok.mail.kapsi.fi>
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
        'desc': 'ARM ETM v3 instruction trace protocol.',
        'longname': 'ARM Embedded Trace Macroblock v3',
        'doc': '''
This decoder stacks on top of the 'uart' PD and decodes packets of
the ARMv7m Embedded Trace Macroblock v3.x.
''',
    },
    'zh_CN': {
        'desc': 'ARM ETM v3 指令跟踪协议。',
        'longname': 'ARM 嵌入式跟踪宏单元 v3',
        'doc': '''
本解码器叠加在「uart」协议解码器之上，用于解码 ARMv7M 嵌入式跟踪宏单元（ETM）v3.x 的数据包。
''',
    },
    'de_DE': {
        'desc': 'ARM-ETM-v3-Instruktions-Trace-Protokoll.',
        'longname': 'ARM-Makroblock für eingebettete Traces v3',
        'doc': '''
Dieser Decoder arbeitet auf dem 'uart'-Protokoll-Decoder und dekodiert Pakete des ARMv7m Embedded Trace Macroblock v3.x.
''',
    },
    'ru_RU': {
        'desc': 'Протокол трассировки инструкций ARM ETM v3.',
        'longname': 'макроблок встроенной трассировки ARM v3',
        'doc': '''
Этот декодер работает поверх декодера протокола «uart» и декодирует пакеты ARMv7m Embedded Trace Macroblock v3.x.
''',
    },
    'es_MX': {
        'desc': 'Protocolo de traza de instrucciones ARM ETM v3.',
        'longname': 'macrobloque de traza embebida ARM v3',
        'doc': '''
Este decodificador se apila sobre el decodificador de protocolo «uart» y decodifica los paquetes del ARMv7m Embedded Trace Macroblock v3.x.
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
