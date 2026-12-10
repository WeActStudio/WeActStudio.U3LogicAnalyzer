##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2017 Christoph Rackwitz <christoph.rackwitz@rwth-aachen.de>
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
        'desc': 'Demodulated morse code protocol.',
        'longname': 'Morse code',
        'doc': '''
Morse code is a method of transmitting text information as a series of
on-off tones.

Details:
https://en.wikipedia.org/wiki/Morse_code
''',
    },
    'zh_CN': {
        'desc': '解调后的莫尔斯电码协议。',
        'longname': '莫尔斯电码',
        'doc': '''
莫尔斯电码是一种把文本信息以一系列通断音的形式传送的方法。

详情：
https://en.wikipedia.org/wiki/Morse_code
''',
    },
    'de_DE': {
        'desc': 'Protokoll für demodulierten Morsecode.',
        'longname': 'Morsecode',
        'doc': '''
Morsecode ist ein Verfahren, Textinformationen als Folge von Ein- und Ausschalt-Tönen zu übertragen.

Details:
https://en.wikipedia.org/wiki/Morse_code
''',
    },
    'ru_RU': {
        'desc': 'Протокол демодулированного кода Морзе.',
        'longname': 'код Морзе',
        'doc': '''
Код Морзе — способ передачи текстовой информации в виде последовательности включаемых и выключаемых тонов.

Подробности:
https://en.wikipedia.org/wiki/Morse_code
''',
    },
    'es_MX': {
        'desc': 'Protocolo de código Morse demodulado.',
        'longname': 'código Morse',
        'doc': '''
El código Morse es un método para transmitir información de texto como una serie de tonos intermitentes.

Detalles:
https://en.wikipedia.org/wiki/Morse_code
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
