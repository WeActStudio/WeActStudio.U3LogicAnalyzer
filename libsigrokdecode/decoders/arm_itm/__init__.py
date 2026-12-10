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
        'desc': 'ARM Cortex-M / ARMv7m ITM trace protocol.',
        'longname': 'ARM Instrumentation Trace Macroblock',
        'doc': '''
This decoder stacks on top of the 'uart' or 'arm_tpiu' PD and decodes the
ARM Cortex-M processor trace data from Instrumentation Trace Macroblock.
''',
    },
    'zh_CN': {
        'desc': 'ARM Cortex-M / ARMv7M ITM 跟踪协议。',
        'longname': 'ARM 仪器化跟踪宏单元',
        'doc': '''
本解码器叠加在「uart」或「arm_tpiu」协议解码器之上，用于解码来自仪器跟踪宏单元（ITM）的 ARM Cortex-M 处理器跟踪数据。
''',
    },
    'de_DE': {
        'desc': 'Trace-Protokoll für ARM Cortex-M / ARMv7m ITM.',
        'longname': 'ARM-Makroblock für Instrumentierungs-Traces',
        'doc': '''
Dieser Decoder arbeitet auf dem 'uart'- oder 'arm_tpiu'-Protokoll-Decoder und dekodiert die Prozessor-Tracedaten des ARM Cortex-M aus dem Instrumentation Trace Macroblock.
''',
    },
    'ru_RU': {
        'desc': 'Протокол трассировки ARM Cortex-M / ARMv7m ITM.',
        'longname': 'макроблок инструментальной трассировки ARM',
        'doc': '''
Этот декодер работает поверх декодера протокола «uart» или «arm_tpiu» и декодирует данные трассировки процессора ARM Cortex-M из Instrumentation Trace Macroblock.
''',
    },
    'es_MX': {
        'desc': 'Protocolo de traza ITM de ARM Cortex-M / ARMv7m.',
        'longname': 'macrobloque de traza de instrumentación ARM',
        'doc': '''
Este decodificador se apila sobre el decodificador de protocolo «uart» o «arm_tpiu» y decodifica los datos de traza del procesador ARM Cortex-M procedentes del Instrumentation Trace Macroblock.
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
