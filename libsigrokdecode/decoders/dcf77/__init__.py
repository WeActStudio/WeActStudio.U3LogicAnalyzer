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
        'desc': 'European longwave time signal (77.5kHz carrier signal).',
        'longname': 'DCF77 time protocol',
        'doc': '''
This PD decodes the DCF77 protocol (a European long-wave time signal that
uses a 77.5kHz carrier frequency).

Details:
http://en.wikipedia.org/wiki/DCF77
''',
    },
    'zh_CN': {
        'desc': '欧洲长波授时信号（77.5 kHz 载波）。',
        'longname': 'DCF77 授时协议',
        'doc': '''
本协议解码器用于解码 DCF77 协议，这是一种使用 77.5 kHz 载波频率的欧洲长波授时信号。

详情：
http://en.wikipedia.org/wiki/DCF77
''',
    },
    'de_DE': {
        'desc': 'Europäisches Langwellen-Zeitsignal (77,5-kHz-Träger).',
        'longname': 'DCF77-Zeitprotokoll',
        'doc': '''
Dieser Protokoll-Decoder dekodiert das DCF77-Protokoll, ein europäisches Langwellen-Zeitsignal mit einer Trägerfrequenz von 77,5 kHz.

Details:
http://en.wikipedia.org/wiki/DCF77
''',
    },
    'ru_RU': {
        'desc': 'Европейский сигнал точного времени на длинных волнах (несущая 77,5 кГц).',
        'longname': 'протокол точного времени DCF77',
        'doc': '''
Этот декодер протокола декодирует протокол DCF77 — европейский сигнал точного времени на длинных волнах с несущей частотой 77,5 кГц.

Подробности:
http://en.wikipedia.org/wiki/DCF77
''',
    },
    'es_MX': {
        'desc': 'Señal horaria europea de onda larga (portadora de 77,5 kHz).',
        'longname': 'protocolo horario DCF77',
        'doc': '''
Este decodificador de protocolo decodifica el protocolo DCF77, una señal horaria europea de onda larga que utiliza una frecuencia portadora de 77,5 kHz.

Detalles:
http://en.wikipedia.org/wiki/DCF77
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
