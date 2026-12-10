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
        'desc': 'Digital Thermal Orientation Sensor (DTOS) protocol.',
        'longname': 'MEMSIC MXC6225XU',
        'doc': '''
This decoder stacks on top of the 'i2c' PD and decodes the MEMSIC MXC6225XU
digital thermal orientation sensor (DTOS) protocol.

The chip's I²C interface supports standard mode and fast mode (max. 400kHz).
Its I²C slave address is 0x2a.
''',
    },
    'zh_CN': {
        'desc': '数字热感方向传感器（DTOS）协议。',
        'doc': '''
本解码器叠加在「i2c」协议解码器之上，用于解码 MEMSIC MXC6225XU 数字热感方向传感器（DTOS）协议。

该芯片的 I²C 接口支持标准模式与快速模式（最高 400 kHz），其 I²C 从机地址为 0x2a。
''',
    },
    'de_DE': {
        'desc': 'Protokoll des digitalen thermischen Orientierungssensors (DTOS).',
        'doc': '''
Dieser Decoder arbeitet auf dem 'i2c'-Protokoll-Decoder und dekodiert das Protokoll des digitalen thermischen Orientierungssensors (DTOS) MEMSIC MXC6225XU.

Die I²C-Schnittstelle des Chips unterstützt den Standard- und den Fast-Modus (max. 400 kHz). Seine I²C-Slave-Adresse ist 0x2a.
''',
    },
    'ru_RU': {
        'desc': 'Протокол цифрового термоориентационного датчика (DTOS).',
        'doc': '''
Этот декодер работает поверх декодера протокола «i2c» и декодирует протокол цифрового термоориентационного датчика (DTOS) MEMSIC MXC6225XU.

Интерфейс I²C этой микросхемы поддерживает стандартный и быстрый режимы (до 400 кГц). Адрес ведомого I²C — 0x2a.
''',
    },
    'es_MX': {
        'desc': 'Protocolo del sensor digital de orientación térmica (DTOS).',
        'doc': '''
Este decodificador se apila sobre el decodificador de protocolo «i2c» y decodifica el protocolo del sensor digital de orientación térmica (DTOS) MEMSIC MXC6225XU.

La interfaz I²C del chip admite el modo estándar y el modo rápido (máx. 400 kHz). Su dirección de esclavo I²C es 0x2a.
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
