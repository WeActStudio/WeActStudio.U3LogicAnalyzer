##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2018 Elias Oenal <sigrok@eliasoenal.com>
## All rights reserved.
##
## Redistribution and use in source and binary forms, with or without
## modification, are permitted provided that the following conditions are met:
##
## 1. Redistributions of source code must retain the above copyright notice,
##    this list of conditions and the following disclaimer.
## 2. Redistributions in binary form must reproduce the above copyright notice,
##    this list of conditions and the following disclaimer in the documentation
##    and/or other materials provided with the distribution.
##
## THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
## AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
## IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
## ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE
## LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
## CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
## SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
## INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
## CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
## ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
## POSSIBILITY OF SUCH DAMAGE.
##

import os

_TEXTS = {
    'en': {
        'desc': '100 Gigabit C form-factor pluggable (CFP) protocol.',
        'longname': '100 Gigabit C form-factor pluggable',
        'doc': '''
This decoder stacks on top of the 'mdio' PD and decodes the CFP 100G
pluggable transceiver protocol.
''',
    },
    'zh_CN': {
        'desc': '100 Gigabit C 型可插拔（CFP）协议。',
        'longname': '100 吉比特 C 型可插拔模块',
        'doc': '''
本解码器叠加在「mdio」协议解码器之上，用于解码 CFP 100G 可插拔收发器协议。
''',
    },
    'de_DE': {
        'desc': 'CFP-Protokoll (100-Gigabit-Steckmodul, C-Formfaktor).',
        'longname': '100-Gigabit-C-Formfaktor-Steckmodul',
        'doc': '''
Dieser Decoder arbeitet auf dem 'mdio'-Protokoll-Decoder und dekodiert das Protokoll des CFP-100G-Steckmodul-Transceivers.
''',
    },
    'ru_RU': {
        'desc': 'Протокол 100-гигабитного трансивера CFP (C form-factor pluggable).',
        'longname': '100-гигабитный модуль C form-factor pluggable',
        'doc': '''
Этот декодер работает поверх декодера протокола «mdio» и декодирует протокол 100-гигабитного трансивера CFP.
''',
    },
    'es_MX': {
        'desc': 'Protocolo CFP (C form-factor pluggable) de 100 gigabits.',
        'longname': 'módulo C form-factor pluggable de 100 gigabits',
        'doc': '''
Este decodificador se apila sobre el decodificador de protocolo «mdio» y decodifica el protocolo del transceptor CFP de 100 G.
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
