##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2014 Sebastien Bourdelin <sebastien.bourdelin@savoirfairelinux.com>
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
        'desc': 'Retrieves the timing jitter between two digital signals.',
        'longname': 'Timing jitter calculation',
        'doc': '''
This protocol decoder retrieves the timing jitter between two digital signals.

It allows to define a clock source channel and a resulting signal channel.

Each time a significant edge is detected in the clock source, we calculate the
elapsed time before the resulting signal answers and report the timing jitter.
''',
    },
    'zh_CN': {
        'desc': '获取两路数字信号之间的时序抖动。',
        'longname': '时序抖动计算',
        'doc': '''
本协议解码器用于获取两路数字信号之间的时序抖动。

它可以指定一路时钟源通道和一路结果信号通道。

每当在时钟源上检测到一个有效边沿，就计算结果信号作出响应之前的经过时间，并报告该时序抖动。
''',
    },
    'de_DE': {
        'desc': 'Ermittelt den Timing-Jitter zwischen zwei digitalen Signalen.',
        'longname': 'Timing-Jitter-Berechnung',
        'doc': '''
Dieser Protokoll-Decoder ermittelt den Timing-Jitter zwischen zwei digitalen Signalen.

Er erlaubt es, einen Kanal als Taktquelle und einen Kanal als Antwortsignal festzulegen.

Jedes Mal, wenn in der Taktquelle eine signifikante Flanke erkannt wird, wird die Zeit bis zur Antwort des Antwortsignals berechnet und der Timing-Jitter ausgegeben.
''',
    },
    'ru_RU': {
        'desc': 'Определение джиттера между двумя цифровыми сигналами.',
        'longname': 'расчёт джиттера',
        'doc': '''
Этот декодер протокола определяет джиттер между двумя цифровыми сигналами.

Можно указать канал источника тактового сигнала и канал сигнала отклика.

Каждый раз, когда на источнике тактового сигнала обнаруживается значимый фронт, вычисляется время до отклика сигнала и выводится значение джиттера.
''',
    },
    'es_MX': {
        'desc': 'Obtiene el jitter temporal entre dos señales digitales.',
        'longname': 'cálculo de jitter temporal',
        'doc': '''
Este decodificador de protocolo obtiene el jitter temporal entre dos señales digitales.

Permite definir un canal como fuente de reloj y un canal como señal resultante.

Cada vez que se detecta un flanco significativo en la fuente de reloj, se calcula el tiempo transcurrido hasta que responde la señal resultante y se informa del jitter temporal.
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
