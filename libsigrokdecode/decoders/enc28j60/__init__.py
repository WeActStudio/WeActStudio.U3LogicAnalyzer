##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2019 Jiahao Li <reg@ljh.me>
##
## Permission is hereby granted, free of charge, to any person obtaining a copy
## of this software and associated documentation files (the "Software"), to deal
## in the Software without restriction, including without limitation the rights
## to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
## copies of the Software, and to permit persons to whom the Software is
## furnished to do so, subject to the following conditions:
##
## The above copyright notice and this permission notice shall be included in all
## copies or substantial portions of the Software.
##
## THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
## IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
## FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
## AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
## LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
## OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
## SOFTWARE.

import os

_TEXTS = {
    'en': {
        'desc': 'Microchip ENC28J60 10Base-T Ethernet controller protocol.',
        'longname': 'Microchip ENC28J60',
        'doc': '''
This decoder stacks on top of the 'spi' PD and decodes the protocol spoken
by the Microchip ENC28J60 Ethernet chip.

Details:
http://ww1.microchip.com/downloads/en/DeviceDoc/39662e.pdf
''',
    },
    'zh_CN': {
        'desc': 'Microchip ENC28J60 10Base-T 以太网控制器协议。',
        'doc': '''
本解码器叠加在「spi」协议解码器之上，用于解码 Microchip ENC28J60 以太网芯片所使用的协议。

详情：
http://ww1.microchip.com/downloads/en/DeviceDoc/39662e.pdf
''',
    },
    'de_DE': {
        'desc': 'Protokoll des Ethernet-Controllers Microchip ENC28J60 (10Base-T).',
        'doc': '''
Dieser Decoder arbeitet auf dem 'spi'-Protokoll-Decoder und dekodiert das Protokoll des Ethernet-Chips Microchip ENC28J60.

Details:
http://ww1.microchip.com/downloads/en/DeviceDoc/39662e.pdf
''',
    },
    'ru_RU': {
        'desc': 'Протокол Ethernet-контроллера Microchip ENC28J60 (10Base-T).',
        'doc': '''
Этот декодер работает поверх декодера протокола «spi» и декодирует протокол Ethernet-микросхемы Microchip ENC28J60.

Подробности:
http://ww1.microchip.com/downloads/en/DeviceDoc/39662e.pdf
''',
    },
    'es_MX': {
        'desc': 'Protocolo del controlador Ethernet Microchip ENC28J60 (10Base-T).',
        'doc': '''
Este decodificador se apila sobre el decodificador de protocolo «spi» y decodifica el protocolo que emplea el chip Ethernet Microchip ENC28J60.

Detalles:
http://ww1.microchip.com/downloads/en/DeviceDoc/39662e.pdf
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
