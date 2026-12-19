##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2012-2015 Uwe Hermann <uwe@hermann-uwe.de>
## Copyright (C) 2019 Zhiyuan Wan <dv.xw@qq.com>
## Copyright (C) 2019 Kongou Hikari <hikari@iloli.bid>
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
## along with this program; if not, write to the Free Software
## Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301 USA
##

'''
JTAG (Joint Test Action Group), also known as "IEEE 1149.1: Standard
Test Access Port and Boundary-Scan Architecture", is a protocol used for
testing, debugging, and flashing various digital ICs.

Details:
https://en.wikipedia.org/wiki/Joint_Test_Action_Group
http://focus.ti.com/lit/an/ssya002c/ssya002c.pdf

This decoder handles a small part of IEEE 1149.7, the so-called CJTAG OSCAN1
format:
http://developers-club.com/posts/237885/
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
        'desc': 'Protocol for testing, debugging, and flashing ICs. This decoder has no ZBS support, it only supports the OSCAN1 format.',
        'longname': 'Compact Joint Test Action Group (IEEE 1149.7)',
        'doc': '''JTAG (Joint Test Action Group), also known as "IEEE 1149.1: Standard
Test Access Port and Boundary-Scan Architecture", is a protocol used for
testing, debugging, and flashing various digital ICs.

Details:
https://en.wikipedia.org/wiki/Joint_Test_Action_Group
http://focus.ti.com/lit/an/ssya002c/ssya002c.pdf

This decoder handles a small part of IEEE 1149.7, the so-called CJTAG OSCAN1
format:
http://developers-club.com/posts/237885/''',
    },
    'zh_CN': {
        'desc': '用于芯片测试、调试与烧录的协议。本解码器不支持 ZBS，只支持 OSCAN1 格式。',
        'longname': '紧凑型联合测试行动组（IEEE 1149.7）',
        'doc': '''JTAG（联合测试行动组）即 "IEEE 1149.1：标准测试访问端口与边界扫描
架构"，是一种用于各类数字芯片测试、调试与烧录的协议。

参考：
https://en.wikipedia.org/wiki/Joint_Test_Action_Group
http://focus.ti.com/lit/an/ssya002c/ssya002c.pdf

本解码器只处理 IEEE 1149.7 的一小部分，即所谓 CJTAG 的 OSCAN1 格式：
http://developers-club.com/posts/237885/''',
    },
    'de_DE': {
        'desc': 'Protokoll zum Testen, Debuggen und Programmieren von ICs. Dieser Decoder unterstützt kein ZBS, nur das OSCAN1-Format.',
        'longname': 'Compact Joint Test Action Group (IEEE 1149.7)',
        'doc': '''JTAG (Joint Test Action Group), auch bekannt als "IEEE 1149.1: Standard
Test Access Port and Boundary-Scan Architecture", ist ein Protokoll zum Testen,
Debuggen und Programmieren verschiedener digitaler ICs.

Details:
https://en.wikipedia.org/wiki/Joint_Test_Action_Group
http://focus.ti.com/lit/an/ssya002c/ssya002c.pdf

Dieser Decoder behandelt einen kleinen Teil von IEEE 1149.7, das sogenannte
CJTAG-OSCAN1-Format:
http://developers-club.com/posts/237885/''',
    },
    'es_MX': {
        'desc': 'Protocolo para probar, depurar y grabar circuitos integrados. Este decodificador no admite ZBS, solo el formato OSCAN1.',
        'longname': 'Compact Joint Test Action Group (IEEE 1149.7)',
        'doc': '''JTAG (Joint Test Action Group), también conocido como "IEEE 1149.1:
Standard Test Access Port and Boundary-Scan Architecture", es un protocolo que
se usa para probar, depurar y grabar diversos circuitos integrados digitales.

Referencias:
https://en.wikipedia.org/wiki/Joint_Test_Action_Group
http://focus.ti.com/lit/an/ssya002c/ssya002c.pdf

Este decodificador cubre una pequeña parte de IEEE 1149.7, el llamado formato
CJTAG OSCAN1:
http://developers-club.com/posts/237885/''',
    },
    'ru_RU': {
        'desc': 'Протокол для тестирования, отладки и прошивки ИС. Этот декодер не поддерживает ZBS, только формат OSCAN1.',
        'longname': 'Compact Joint Test Action Group (IEEE 1149.7)',
        'doc': '''JTAG (Joint Test Action Group), он же "IEEE 1149.1: Standard Test Access
Port and Boundary-Scan Architecture", — протокол для тестирования, отладки и
прошивки различных цифровых ИС.

Подробности:
https://en.wikipedia.org/wiki/Joint_Test_Action_Group
http://focus.ti.com/lit/an/ssya002c/ssya002c.pdf

Этот декодер обрабатывает небольшую часть IEEE 1149.7 — так называемый формат
CJTAG OSCAN1:
http://developers-club.com/posts/237885/''',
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
