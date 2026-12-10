##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2020 Gerhard Sittig <gerhard.sittig@gmx.net>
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
        'desc': 'PJDL, a single wire serial link layer for PJON.',
        'longname': 'Padded Jittering Data Link',
        'doc': '''
This protocol decoder interprets the PJDL data link of the PJON protocol.
Bytes and frames get extracted from single wire serial communication
(which often is referred to as "software bitbang" because that's what
the Arduino reference implementation happens to do).
''',
    },
    'zh_CN': {
        'desc': 'PJDL，PJON 的单线串行链路层。',
        'longname': '填充抖动数据链路',
        'doc': '''
本协议解码器解析 PJON 协议的 PJDL 数据链路。它从单线串行通信中提取字节与帧（这种通信常被称为「软件位脉冲」，因为 Arduino 参考实现正是这样做的）。
''',
    },
    'de_DE': {
        'desc': 'PJDL, eine Eindraht-Serienverbindungsschicht für PJON.',
        'longname': 'Padded Jittering Data Link',
        'doc': '''
Dieser Protokoll-Decoder interpretiert die PJDL-Datenverbindung des PJON-Protokolls. Bytes und Frames werden aus der Eindraht-Serienkommunikation extrahiert (die oft als "Software-Bitbang" bezeichnet wird, weil die Arduino-Referenzimplementierung genau das tut).
''',
    },
    'ru_RU': {
        'desc': 'PJDL — однопроводный канальный уровень для PJON.',
        'longname': 'канал передачи данных Padded Jittering',
        'doc': '''
Этот декодер протокола интерпретирует канальный уровень PJDL протокола PJON. Байты и кадры извлекаются из однопроводной последовательной связи (её часто называют «программным битбангом», поскольку именно так работает эталонная реализация для Arduino).
''',
    },
    'es_MX': {
        'desc': 'PJDL, capa de enlace serie de un solo hilo para PJON.',
        'longname': 'enlace de datos Padded Jittering',
        'doc': '''
Este decodificador de protocolo interpreta el enlace de datos PJDL del protocolo PJON. Extrae bytes y tramas de la comunicación serie de un solo hilo (a la que a menudo se llama «bitbang por software» porque eso es lo que hace la implementación de referencia para Arduino).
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
