##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2013 Uwe Hermann <uwe@hermann-uwe.de>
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
        'desc': 'Musical Instrument Digital Interface (MIDI) protocol.',
        'longname': 'Musical Instrument Digital Interface',
        'doc': '''
This decoder stacks on top of the 'uart' PD and decodes the MIDI
(Musical Instrument Digital Interface) protocol.

MIDI is layered on top of the UART (async serial) protocol, with a fixed
baud rate of 31250 baud (+/- 1%) and 8n1 settings. Bytes are sent LSB-first.
''',
    },
    'zh_CN': {
        'desc': '乐器数字接口（MIDI）协议。',
        'longname': '乐器数字接口',
        'doc': '''
本解码器叠加在「uart」协议解码器之上，用于解码 MIDI（乐器数字接口）协议。

MIDI 建立在 UART（异步串行）协议之上，波特率固定为 31250（±1%），采用 8n1 设置。字节按低位在前的方式发送。
''',
    },
    'de_DE': {
        'desc': 'Musical Instrument Digital Interface (MIDI).',
        'longname': 'Musical Instrument Digital Interface',
        'doc': '''
Dieser Decoder arbeitet auf dem 'uart'-Protokoll-Decoder und dekodiert das MIDI-Protokoll (Musical Instrument Digital Interface).

MIDI setzt auf dem UART-Protokoll (asynchron seriell) mit einer festen Baudrate von 31250 Baud (±1 %) und der Einstellung 8n1 auf. Die Bytes werden mit dem niederwertigsten Bit zuerst übertragen.
''',
    },
    'ru_RU': {
        'desc': 'Протокол Musical Instrument Digital Interface (MIDI).',
        'longname': 'цифровой интерфейс музыкальных инструментов',
        'doc': '''
Этот декодер работает поверх декодера протокола «uart» и декодирует протокол MIDI (Musical Instrument Digital Interface).

MIDI надстроен над протоколом UART (асинхронный последовательный) с фиксированной скоростью 31250 бод (±1 %) и настройкой 8n1. Байты передаются младшим битом вперёд.
''',
    },
    'es_MX': {
        'desc': 'Protocolo Musical Instrument Digital Interface (MIDI).',
        'longname': 'interfaz digital de instrumentos musicales',
        'doc': '''
Este decodificador se apila sobre el decodificador de protocolo «uart» y decodifica el protocolo MIDI (Musical Instrument Digital Interface).

MIDI se apoya en el protocolo UART (serie asíncrono) con una velocidad en baudios fija de 31250 (±1 %) y configuración 8n1. Los bytes se envían con el bit menos significativo primero.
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
