##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2012 Uwe Hermann <uwe@hermann-uwe.de>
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
        'desc': 'Protocol for testing, debugging, and flashing ICs.',
        'longname': 'Compact Joint Test Action Group (IEEE 1149.7)',
        'doc': '''
JTAG (Joint Test Action Group), a.k.a. "IEEE 1149.1: Standard Test Access Port
and Boundary-Scan Architecture", is a protocol used for testing, debugging,
and flashing various digital ICs.

Details:
https://en.wikipedia.org/wiki/Joint_Test_Action_Group
http://focus.ti.com/lit/an/ssya002c/ssya002c.pdf

This decoder handles a tiny part of IEEE 1149.7, the CJTAG OSCAN1 format.
ZBS is currently not supported.

Details:
http://developers-club.com/posts/237885/
''',
    },
    'zh_CN': {
        'desc': '用于集成电路测试、调试与烧写的协议。',
        'longname': '紧凑型边界扫描测试接口（IEEE 1149.7）',
        'doc': '''
JTAG（Joint Test Action Group），又称「IEEE 1149.1：标准测试访问端口与边界扫描结构」，是一种用于集成电路测试、调试与烧写的协议。

详情：
https://en.wikipedia.org/wiki/Joint_Test_Action_Group
http://focus.ti.com/lit/an/ssya002c/ssya002c.pdf

本解码器只处理 IEEE 1149.7 中的一小部分，即 CJTAG 的 OSCAN1 格式。目前不支持 ZBS。

详情：
http://developers-club.com/posts/237885/
''',
    },
    'de_DE': {
        'desc': 'Protokoll zum Testen, Debuggen und Programmieren von ICs.',
        'longname': 'Compact Joint Test Action Group (IEEE 1149.7)',
        'doc': '''
JTAG (Joint Test Action Group), auch bekannt als "IEEE 1149.1: Standard Test Access Port and Boundary-Scan Architecture", ist ein Protokoll zum Testen, Debuggen und Programmieren verschiedener digitaler ICs.

Details:
https://en.wikipedia.org/wiki/Joint_Test_Action_Group
http://focus.ti.com/lit/an/ssya002c/ssya002c.pdf

Dieser Decoder behandelt nur einen kleinen Teil von IEEE 1149.7, nämlich das CJTAG-Format OSCAN1. ZBS wird derzeit nicht unterstützt.

Details:
http://developers-club.com/posts/237885/
''',
    },
    'ru_RU': {
        'desc': 'Протокол для тестирования, отладки и прошивки микросхем.',
        'longname': 'Compact Joint Test Action Group (IEEE 1149.7)',
        'doc': '''
JTAG (Joint Test Action Group), также известный как «IEEE 1149.1: Standard Test Access Port and Boundary-Scan Architecture», — протокол для тестирования, отладки и прошивки различных цифровых микросхем.

Подробности:
https://en.wikipedia.org/wiki/Joint_Test_Action_Group
http://focus.ti.com/lit/an/ssya002c/ssya002c.pdf

Этот декодер обрабатывает лишь малую часть IEEE 1149.7 — формат CJTAG OSCAN1. ZBS в настоящее время не поддерживается.

Подробности:
http://developers-club.com/posts/237885/
''',
    },
    'es_MX': {
        'desc': 'Protocolo para probar, depurar y grabar circuitos integrados.',
        'longname': 'Compact Joint Test Action Group (IEEE 1149.7)',
        'doc': '''
JTAG (Joint Test Action Group), también conocido como «IEEE 1149.1: Standard Test Access Port and Boundary-Scan Architecture», es un protocolo que se usa para probar, depurar y grabar diversos circuitos integrados digitales.

Detalles:
https://en.wikipedia.org/wiki/Joint_Test_Action_Group
http://focus.ti.com/lit/an/ssya002c/ssya002c.pdf

Este decodificador trata solo una parte pequeña de IEEE 1149.7, el formato OSCAN1 de CJTAG. Por ahora no se admite ZBS.

Detalles:
http://developers-club.com/posts/237885/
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
