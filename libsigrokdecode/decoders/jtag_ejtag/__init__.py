##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2018 Vladislav Ivanov <vlad.ivanov@lab-systems.ru>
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
        'desc': 'MIPS EJTAG protocol.',
        'longname': 'Joint Test Action Group / EJTAG (MIPS)',
        'doc': '''
This decoder stacks on top of the 'jtag' PD and decodes JTAG data specific
to the MIPS EJTAG protocol.
''',
    },
    'zh_CN': {
        'desc': 'MIPS EJTAG 协议。',
        'longname': '边界扫描测试接口 / EJTAG（MIPS）',
        'doc': '''
本解码器叠加在「jtag」协议解码器之上，用于解码 MIPS EJTAG 协议专有的 JTAG 数据。
''',
    },
    'de_DE': {
        'desc': 'MIPS-EJTAG-Protokoll.',
        'longname': 'Joint Test Action Group / EJTAG (MIPS)',
        'doc': '''
Dieser Decoder arbeitet auf dem 'jtag'-Protokoll-Decoder und dekodiert die für das MIPS-EJTAG-Protokoll spezifischen JTAG-Daten.
''',
    },
    'ru_RU': {
        'desc': 'Протокол MIPS EJTAG.',
        'longname': 'Joint Test Action Group / EJTAG (MIPS)',
        'doc': '''
Этот декодер работает поверх декодера протокола «jtag» и декодирует данные JTAG, специфичные для протокола MIPS EJTAG.
''',
    },
    'es_MX': {
        'desc': 'Protocolo MIPS EJTAG.',
        'longname': 'Joint Test Action Group / EJTAG (MIPS)',
        'doc': '''
Este decodificador se apila sobre el decodificador de protocolo «jtag» y decodifica los datos JTAG específicos del protocolo MIPS EJTAG.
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
