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
        'desc': 'Demux I²C packets into per-slave-address streams.',
        'longname': 'I²C demultiplexer',
        'doc': '''
This is a generic I²C demultiplexing protocol decoder.

It takes an I²C stream as input and outputs multiple I²C streams, each
stream containing only I²C packets for one specific I²C slave.
''',
    },
    'zh_CN': {
        'desc': '将 I²C 数据包分流为按从机地址区分的独立流。',
        'longname': 'I²C 解复用器',
        'doc': '''
这是一个通用的 I²C 解复用协议解码器。

它以 I²C 数据流为输入，输出多路 I²C 数据流，每路只包含发往某一个 I²C 从机的数据包。
''',
    },
    'de_DE': {
        'desc': 'Teilt I²C-Pakete in Ströme je Slave-Adresse auf.',
        'longname': 'I²C-Demultiplexer',
        'doc': '''
Dies ist ein allgemeiner I²C-Demultiplex-Protokoll-Decoder.

Er nimmt einen I²C-Strom als Eingabe und gibt mehrere I²C-Ströme aus, von denen jeder nur die I²C-Pakete für einen bestimmten I²C-Slave enthält.
''',
    },
    'ru_RU': {
        'desc': 'Разделение пакетов I²C на потоки по адресу ведомого.',
        'longname': 'демультиплексор I²C',
        'doc': '''
Это универсальный декодер протокола демультиплексирования I²C.

Он принимает поток I²C и выдаёт несколько потоков I²C, каждый из которых содержит только пакеты для одного конкретного ведомого I²C.
''',
    },
    'es_MX': {
        'desc': 'Divide los paquetes I²C en flujos por dirección de esclavo.',
        'longname': 'demultiplexor I²C',
        'doc': '''
Este es un decodificador de protocolo genérico de demultiplexación de I²C.

Toma un flujo I²C como entrada y entrega varios flujos I²C, cada uno con solo los paquetes I²C de un esclavo I²C concreto.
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
