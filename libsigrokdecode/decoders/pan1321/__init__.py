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
        'desc': 'Bluetooth RF module with Serial Port Profile (SPP).',
        'longname': 'Panasonic PAN1321',
        'doc': '''
This decoder stacks on top of the 'uart' PD and decodes the Panasonic PAN1321
Bluetooth module Serial Port Profile (SPP) protocol.
''',
    },
    'zh_CN': {
        'desc': '支持串口协议（SPP）的蓝牙射频模块。',
        'doc': '''
本解码器叠加在「uart」协议解码器之上，用于解码 Panasonic PAN1321 蓝牙模块的串口协议（SPP）。
''',
    },
    'de_DE': {
        'desc': 'Bluetooth-Funkmodul mit Serial Port Profile (SPP).',
        'doc': '''
Dieser Decoder arbeitet auf dem 'uart'-Protokoll-Decoder und dekodiert das Serial-Port-Profile-Protokoll (SPP) des Bluetooth-Moduls Panasonic PAN1321.
''',
    },
    'ru_RU': {
        'desc': 'Радиомодуль Bluetooth с профилем последовательного порта (SPP).',
        'doc': '''
Этот декодер работает поверх декодера протокола «uart» и декодирует протокол профиля последовательного порта (SPP) модуля Bluetooth Panasonic PAN1321.
''',
    },
    'es_MX': {
        'desc': 'Módulo de RF Bluetooth con perfil de puerto serie (SPP).',
        'doc': '''
Este decodificador se apila sobre el decodificador de protocolo «uart» y decodifica el protocolo del perfil de puerto serie (SPP) del módulo Bluetooth Panasonic PAN1321.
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
