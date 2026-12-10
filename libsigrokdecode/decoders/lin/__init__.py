##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2018 Stephan Thiele <stephan.thiele@mailbox.org>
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
        'desc': 'Local Interconnect Network (LIN) protocol.',
        'longname': 'Local Interconnect Network',
        'doc': '''
This decoder stacks on top of the 'uart' PD and decodes the LIN
(Local Interconnect Network) protocol.

LIN is layered on top of the UART (async serial) protocol, with 8n1 settings.
Bytes are sent LSB-first.
''',
    },
    'zh_CN': {
        'desc': '局域互联网络（LIN）协议。',
        'longname': '局域互联网络',
        'doc': '''
本解码器叠加在「uart」协议解码器之上，用于解码 LIN（局域互联网络）协议。

LIN 建立在 UART（异步串行）协议之上，采用 8n1 设置。字节按低位在前的方式发送。
''',
    },
    'de_DE': {
        'desc': 'Local Interconnect Network (LIN).',
        'longname': 'Local Interconnect Network',
        'doc': '''
Dieser Decoder arbeitet auf dem 'uart'-Protokoll-Decoder und dekodiert das LIN-Protokoll (Local Interconnect Network).

LIN setzt auf dem UART-Protokoll (asynchron seriell) mit der Einstellung 8n1 auf. Die Bytes werden mit dem niederwertigsten Bit zuerst übertragen.
''',
    },
    'ru_RU': {
        'desc': 'Протокол Local Interconnect Network (LIN).',
        'longname': 'локальная сеть межсоединений',
        'doc': '''
Этот декодер работает поверх декодера протокола «uart» и декодирует протокол LIN (Local Interconnect Network).

LIN надстроен над протоколом UART (асинхронный последовательный) с настройкой 8n1. Байты передаются младшим битом вперёд.
''',
    },
    'es_MX': {
        'desc': 'Protocolo Local Interconnect Network (LIN).',
        'longname': 'red de interconexión local',
        'doc': '''
Este decodificador se apila sobre el decodificador de protocolo «uart» y decodifica el protocolo LIN (Local Interconnect Network).

LIN se apoya en el protocolo UART (serie asíncrono) con configuración 8n1. Los bytes se envían con el bit menos significativo primero.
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
