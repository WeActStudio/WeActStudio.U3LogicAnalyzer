##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2018 Steve R <steversig@virginmedia.com>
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
        'desc': 'On-off keying protocol.',
        'longname': 'On-off keying',
        'doc': '''
OOK decodes On-off keying based remote control protocols.

It is aimed at 433MHz but should also work with other common RC frequencies.
The input can be captured directly from a transmitter (before the modulation
stage) or demodulated by an RF receiver.

Over the air captured traces will be a lot noisier and will probably need the
area of interest to be zoomed onto, then selected with the "Cursors" and the
"Save Selected Range As" feature to be used to extract it from the noise.

There is a limited amount of pre-filtering and garbage removal built into the
decoder which can sometimes extract signals directly from a larger over the air
trace. It depends heavily on your environment.
''',
    },
    'zh_CN': {
        'desc': '开关键控（OOK）协议。',
        'longname': '开关键控',
        'doc': '''
OOK 用于解码基于开关键控的遥控协议。

它面向 433 MHz，但也适用于其他常见的遥控频率。输入信号既可以直接从发射端（调制级之前）采集，也可以取自射频接收机的解调输出。

空中采集的波形噪声大得多，通常需要把感兴趣的区间放大，用「光标」选中，再通过「将选中区间另存为」功能把它从噪声中提取出来。

解码器内置了有限的预滤波与垃圾数据剔除，有时能直接从较大范围的空中波形中提取出信号，效果在很大程度上取决于所处的电磁环境。
''',
    },
    'de_DE': {
        'desc': 'On-Off-Keying-Protokoll.',
        'longname': 'On-Off-Keying',
        'doc': '''
OOK dekodiert Fernbedienungsprotokolle auf Basis von On-Off-Keying.

Der Decoder ist auf 433 MHz ausgelegt, sollte aber auch mit anderen gängigen Fernbedienungsfrequenzen funktionieren. Das Eingangssignal kann direkt am Sender (vor der Modulationsstufe) abgegriffen oder vom Demodulatorausgang eines HF-Empfängers zugeführt werden.

Über die Luft aufgenommene Verläufe sind deutlich verrauschter; in der Regel muss der interessierende Bereich herangezoomt, mit den "Cursors" ausgewählt und über "Save Selected Range As" aus dem Rauschen herausgelöst werden.

Der Decoder enthält eine begrenzte Vorfilterung und Rauschunterdrückung, die mitunter Signale direkt aus einem größeren Luftschnittstellen-Verlauf herauslösen kann. Das hängt stark von der Umgebung ab.
''',
    },
    'ru_RU': {
        'desc': 'Протокол амплитудной манипуляции (OOK).',
        'longname': 'амплитудная манипуляция',
        'doc': '''
OOK декодирует протоколы дистанционного управления на основе амплитудной манипуляции (включение-выключение несущей).

Декодер рассчитан на 433 МГц, но должен работать и на других распространённых частотах пультов. Входной сигнал можно снимать непосредственно с передатчика (до каскада модуляции) либо с выхода демодулятора радиоприёмника.

Записи, снятые «из эфира», значительно шумнее: обычно требуется увеличить интересующий участок, выделить его «курсорами» и через функцию «сохранить выделенный диапазон как» извлечь из шума.

В декодер встроены ограниченные предварительная фильтрация и отбраковка мусора, которые иногда позволяют выделить сигнал прямо из более широкой эфирной записи. Результат сильно зависит от электромагнитной обстановки.
''',
    },
    'es_MX': {
        'desc': 'Protocolo de modulación on-off (OOK).',
        'longname': 'modulación on-off',
        'doc': '''
OOK decodifica protocolos de mando a distancia basados en modulación on-off.

Está pensado para 433 MHz, pero también debería funcionar con otras frecuencias habituales de mando a distancia. La entrada se puede capturar directamente del transmisor (antes de la etapa de modulación) o demodulada por un receptor de RF.

Las capturas tomadas «del aire» son mucho más ruidosas y normalmente exigen ampliar la zona de interés, seleccionarla con los «cursores» y usar la función «guardar el rango seleccionado como» para extraerla del ruido.

El decodificador incorpora un filtrado previo y una eliminación de basura limitados que a veces permiten extraer señales directamente de una captura aérea más amplia. Depende mucho del entorno.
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
