##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2018 Stefan Brüns <stefan.bruens@rwth-aachen.de>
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
        'desc': 'Count the number of edges in a signal.',
        'longname': 'Edge counter',
        'doc': '''
This decoder is a simple edge counter.

It can count rising and/or falling edges, provides an optional reset
signal. It can also divide the count to e.g. count the number of
fixed-length words (where a word corresponds to e.g. 9 clock edges).
''',
    },
    'zh_CN': {
        'desc': '统计信号中的边沿数量。',
        'longname': '边沿计数器',
        'doc': '''
本解码器是一个简单的边沿计数器。

它可以统计上升沿和／或下降沿，并提供可选的复位信号。它还可以对计数进行分频，例如统计定长字的数量（一个字对应例如 9 个时钟边沿）。
''',
    },
    'de_DE': {
        'desc': 'Zählt die Flanken in einem Signal.',
        'longname': 'Flankenzähler',
        'doc': '''
Dieser Decoder ist ein einfacher Flankenzähler.

Er kann steigende und/oder fallende Flanken zählen und stellt ein optionales Rücksetzsignal bereit. Außerdem lässt sich der Zähler teilen, um etwa die Anzahl von Wörtern fester Länge zu zählen (ein Wort entspricht z. B. 9 Taktflanken).
''',
    },
    'ru_RU': {
        'desc': 'Подсчёт количества фронтов в сигнале.',
        'longname': 'счётчик фронтов',
        'doc': '''
Этот декодер представляет собой простой счётчик фронтов.

Он может считать возрастающие и/или убывающие фронты и имеет необязательный сигнал сброса. Кроме того, счёт можно делить, чтобы, например, подсчитывать количество слов фиксированной длины (слово соответствует, например, 9 тактовым фронтам).
''',
    },
    'es_MX': {
        'desc': 'Cuenta el número de flancos de una señal.',
        'longname': 'contador de flancos',
        'doc': '''
Este decodificador es un contador de flancos sencillo.

Puede contar flancos de subida y/o de bajada y proporciona una señal de reinicio opcional. También puede dividir el conteo para, por ejemplo, contar el número de palabras de longitud fija (una palabra corresponde, por ejemplo, a 9 flancos de reloj).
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
