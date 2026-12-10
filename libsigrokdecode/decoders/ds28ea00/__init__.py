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
        'desc': '1-Wire digital thermometer with Sequence Detect and PIO.',
        'longname': 'Maxim DS28EA00 1-Wire digital thermometer',
        'doc': '''
This decoder stacks on top of the 'onewire_network' PD and decodes the
Maxim DS28EA00 1-Wire digital thermometer protocol.
''',
    },
    'zh_CN': {
        'desc': '带序列检测与 PIO 的 1-Wire 数字温度计。',
        'longname': 'Maxim DS28EA00 1-Wire 数字温度计',
        'doc': '''
本解码器叠加在「onewire_network」协议解码器之上，用于解码 Maxim DS28EA00 1-Wire 数字温度计协议。
''',
    },
    'de_DE': {
        'desc': 'Digitales 1-Wire-Thermometer mit Sequence Detect und PIO.',
        'longname': 'Maxim DS28EA00, digitales 1-Wire-Thermometer',
        'doc': '''
Dieser Decoder arbeitet auf dem 'onewire_network'-Protokoll-Decoder und dekodiert das Protokoll des digitalen 1-Wire-Thermometers Maxim DS28EA00.
''',
    },
    'ru_RU': {
        'desc': 'Цифровой термометр 1-Wire с определением последовательности и PIO.',
        'longname': 'Maxim DS28EA00, цифровой термометр 1-Wire',
        'doc': '''
Этот декодер работает поверх декодера протокола «onewire_network» и декодирует протокол цифрового термометра 1-Wire Maxim DS28EA00.
''',
    },
    'es_MX': {
        'desc': 'Termómetro digital 1-Wire con detección de secuencia y PIO.',
        'longname': 'Maxim DS28EA00, termómetro digital 1-Wire',
        'doc': '''
Este decodificador se apila sobre el decodificador de protocolo «onewire_network» y decodifica el protocolo del termómetro digital 1-Wire Maxim DS28EA00.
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
