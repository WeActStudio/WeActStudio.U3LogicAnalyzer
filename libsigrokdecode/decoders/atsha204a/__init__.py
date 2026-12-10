##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2018 Michalis Pappas <mpappas@fastmail.fm>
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
        'desc': 'Microchip ATSHA204A family crypto authentication protocol.',
        'longname': 'Microchip ATSHA204A',
        'doc': '''
This decoder stacks on top of the 'i2c' PD and decodes the
Microchip ATSHA204A and ATECC508A crypto authentication protocol.

The decoder might also support the following devices (untested):
 * ATSHA204
 * ATECC108
 * ATECC108A
''',
    },
    'zh_CN': {
        'desc': 'Microchip ATSHA204A 系列加密认证协议。',
        'doc': '''
本解码器叠加在「i2c」协议解码器之上，用于解码 Microchip ATSHA204A 与 ATECC508A 加密认证协议。

本解码器可能还支持以下器件（尚未验证）：
 * ATSHA204
 * ATECC108
 * ATECC108A
''',
    },
    'de_DE': {
        'desc': 'Krypto-Authentifizierungsprotokoll der Microchip-ATSHA204A-Familie.',
        'doc': '''
Dieser Decoder arbeitet auf dem 'i2c'-Protokoll-Decoder und dekodiert das Krypto-Authentifizierungsprotokoll von Microchip ATSHA204A und ATECC508A.

Möglicherweise unterstützt der Decoder auch die folgenden Geräte (ungetestet):
 * ATSHA204
 * ATECC108
 * ATECC108A
''',
    },
    'ru_RU': {
        'desc': 'Протокол криптографической аутентификации семейства Microchip ATSHA204A.',
        'doc': '''
Этот декодер работает поверх декодера протокола «i2c» и декодирует протокол криптографической аутентификации Microchip ATSHA204A и ATECC508A.

Возможно, декодер поддерживает также следующие устройства (не проверено):
 * ATSHA204
 * ATECC108
 * ATECC108A
''',
    },
    'es_MX': {
        'desc': 'Protocolo de autenticación criptográfica de la familia Microchip ATSHA204A.',
        'doc': '''
Este decodificador se apila sobre el decodificador de protocolo «i2c» y decodifica el protocolo de autenticación criptográfica de Microchip ATSHA204A y ATECC508A.

Es posible que el decodificador también admita los siguientes dispositivos (sin probar):
 * ATSHA204
 * ATECC108
 * ATECC108A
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
