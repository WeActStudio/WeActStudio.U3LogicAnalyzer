##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2019 Federico Cerutti <federico@ceres-c.it>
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
        'desc': 'SLE 4418/28/32/42 memory card serial protocol',
        'longname': 'SLE44xx memory card',
        'doc': '''
SLE 4418/28/32/42 memory cards implement a 2-wire protocol (CLK and I/O)
for data communication, along with the RST signal which resets the card's
internal state, and can terminate currently executing long memory reads.
''',
    },
    'zh_CN': {
        'desc': 'SLE 4418/28/32/42 存储卡串行协议。',
        'longname': 'SLE44xx 存储卡',
        'doc': '''
SLE 4418/28/32/42 存储卡采用两线协议（CLK 与 I/O）传输数据，另有 RST 信号用于复位卡的内部状态，并可中止正在执行的长时间存储器读取。
''',
    },
    'de_DE': {
        'desc': 'Serielles Protokoll der Speicherkarten SLE 4418/28/32/42.',
        'longname': 'SLE44xx-Speicherkarte',
        'doc': '''
Die Speicherkarten SLE 4418/28/32/42 verwenden ein Zweidrahtprotokoll (CLK und I/O) für die Datenkommunikation sowie das RST-Signal, das den internen Zustand der Karte zurücksetzt und laufende lange Speicherlesevorgänge abbrechen kann.
''',
    },
    'ru_RU': {
        'desc': 'Последовательный протокол карт памяти SLE 4418/28/32/42.',
        'longname': 'карта памяти SLE44xx',
        'doc': '''
Карты памяти SLE 4418/28/32/42 используют двухпроводный протокол (CLK и I/O) для передачи данных, а также сигнал RST, который сбрасывает внутреннее состояние карты и может прерывать выполняемое длительное чтение памяти.
''',
    },
    'es_MX': {
        'desc': 'Protocolo serie de las tarjetas de memoria SLE 4418/28/32/42.',
        'longname': 'tarjeta de memoria SLE44xx',
        'doc': '''
Las tarjetas de memoria SLE 4418/28/32/42 emplean un protocolo de dos hilos (CLK e I/O) para la comunicación de datos, junto con la señal RST, que reinicia el estado interno de la tarjeta y puede terminar las lecturas largas de memoria en curso.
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
