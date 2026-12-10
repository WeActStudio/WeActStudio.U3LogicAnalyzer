##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2016 Elias Oenal <sigrok@eliasoenal.com>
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
        'desc': 'MII management bus between MAC and PHY.',
        'longname': 'Management Data Input/Output',
        'doc': '''
The MDIO (Management Data Input/Output) protocol decoder supports the
MII Management serial bus (a bidirectional bus between the PHY and the STA),
with a clock line (MDC) and a bi-directional data line (MDIO).

MDIO is also known as SMI (Serial Management Interface).

It's part of the Ethernet standard.
''',
    },
    'zh_CN': {
        'desc': 'MAC 与 PHY 之间的 MII 管理总线。',
        'longname': '管理数据输入输出',
        'doc': '''
MDIO（Management Data Input/Output，管理数据输入输出）协议解码器支持 MII 管理串行总线（PHY 与 STA 之间的双向总线），包含一根时钟线（MDC）和一根双向数据线（MDIO）。

MDIO 也称为 SMI（串行管理接口）。

它属于以太网标准的一部分。
''',
    },
    'de_DE': {
        'desc': 'MII-Management-Bus zwischen MAC und PHY.',
        'longname': 'Management Data Input/Output',
        'doc': '''
Der Protokoll-Decoder für MDIO (Management Data Input/Output) unterstützt den seriellen MII-Management-Bus (einen bidirektionalen Bus zwischen PHY und STA) mit einer Taktleitung (MDC) und einer bidirektionalen Datenleitung (MDIO).

MDIO ist auch als SMI (Serial Management Interface) bekannt.

Er ist Teil des Ethernet-Standards.
''',
    },
    'ru_RU': {
        'desc': 'Шина управления MII между MAC и PHY.',
        'longname': 'интерфейс управления данными',
        'doc': '''
Декодер протокола MDIO (Management Data Input/Output) поддерживает последовательную шину управления MII (двунаправленная шина между PHY и STA) с линией тактового сигнала (MDC) и двунаправленной линией данных (MDIO).

MDIO также известна как SMI (Serial Management Interface).

Она входит в стандарт Ethernet.
''',
    },
    'es_MX': {
        'desc': 'Bus de gestión MII entre MAC y PHY.',
        'longname': 'entrada y salida de datos de gestión',
        'doc': '''
El decodificador del protocolo MDIO (Management Data Input/Output) admite el bus serie de gestión MII (un bus bidireccional entre el PHY y la STA), con una línea de reloj (MDC) y una línea de datos bidireccional (MDIO).

MDIO también se conoce como SMI (Serial Management Interface).

Forma parte del estándar Ethernet.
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
