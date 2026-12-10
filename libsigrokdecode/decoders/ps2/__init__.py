##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2016 Daniel Schulte <trilader@schroedingers-bit.net>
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
## along with this program.  If not, see <http://www.gnu.org/licenses/>.
##

import os

_TEXTS = {
    'en': {
        'desc': 'PS/2 keyboard/mouse interface.',
        'longname': 'PS/2',
        'doc': '''
This protocol decoder can decode PS/2 device -> host communication.

Host -> device communication is currently not supported.
''',
    },
    'zh_CN': {
        'desc': 'PS/2 键盘／鼠标接口。',
        'doc': '''
本协议解码器可以解码 PS/2 从设备到主机的通信。

目前不支持主机到从设备的通信。
''',
    },
    'de_DE': {
        'desc': 'PS/2-Schnittstelle für Tastatur und Maus.',
        'doc': '''
Dieser Protokoll-Decoder kann die Kommunikation vom PS/2-Gerät zum Host dekodieren.

Die Kommunikation vom Host zum Gerät wird derzeit nicht unterstützt.
''',
    },
    'ru_RU': {
        'desc': 'Интерфейс клавиатуры и мыши PS/2.',
        'doc': '''
Этот декодер протокола может декодировать обмен от устройства PS/2 к хосту.

Обмен от хоста к устройству в настоящее время не поддерживается.
''',
    },
    'es_MX': {
        'desc': 'Interfaz de teclado y ratón PS/2.',
        'doc': '''
Este decodificador de protocolo puede decodificar la comunicación del dispositivo PS/2 hacia el host.

Por ahora no se admite la comunicación del host hacia el dispositivo.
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
