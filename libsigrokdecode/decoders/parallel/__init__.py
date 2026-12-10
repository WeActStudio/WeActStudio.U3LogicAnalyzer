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
        'desc': 'Generic parallel synchronous bus.',
        'longname': 'Parallel sync bus',
        'doc': '''
This protocol decoder can decode synchronous parallel buses with various
data bits/channels counts, an (optional) clock line, and an (optional)
select/enable/reset line.

Data bits are taken from the decoder's lowest connected input pins. The
input signal's data lines count need not span the full amount of the
decoder's maximum supported data lines count. Not connected data lines
are assumed to be low.

Example use cases are: Connect D3/D2/D1/D0 (and CLK) to a 4-bit bus.
Connect D7 and D6 to inspect the two most significant bits of an 8-bit
bus (and have 8-bit values shown instead of just 2-bit values).

When provided, the specified clock edge determines when data lines get
sampled. Without a clock spec, each transition on any of the data lines
will be shown, which can become busy/noisy depending on the input data.

Another signal optionally can control the period of time within which
the data lines' bit pattern gets interpreted. Typical use cases would be
reset, or select, or enable signals that are related to the bus' data
communication. This optional signal can also improve synchronization to
wider payload data which spans several bus cycles (multiplexing).
''',
    },
    'zh_CN': {
        'desc': '通用并行同步总线。',
        'longname': '并行同步总线',
        'doc': '''
本协议解码器可以解码同步并行总线，数据位数／通道数可变，并可选配时钟线，以及选通／使能／复位线。

数据位取自解码器所连接的最低几个输入引脚。输入信号的数据线数量不必占满解码器支持的全部数据线。未连接的数据线视为低电平。

典型用法例如：把 D3/D2/D1/D0（以及 CLK）接到 4 位总线上；把 D7 和 D6 接上，用于观察 8 位总线的高两位（此时显示 8 位数值，而不是只有 2 位）。

如果指定了时钟边沿，数据线就在该边沿被采样。不指定时钟时，任一数据线上的每次跳变都会显示出来，是否显得杂乱取决于输入数据。

还可以用另一路信号控制数据线位模式的有效时间段。典型用法是复位、选通或使能信号，它们与总线的数据通信相关。这路可选信号还能改善与跨越多个总线周期（多路复用）的较宽有效载荷之间的同步。
''',
    },
    'de_DE': {
        'desc': 'Allgemeiner paralleler Synchronbus.',
        'longname': 'Paralleler Synchronbus',
        'doc': '''
Dieser Protokoll-Decoder kann synchrone Parallelbusse mit unterschiedlicher Anzahl von Datenbits bzw. Kanälen dekodieren, mit optionaler Taktleitung und optionaler Auswahl-, Freigabe- oder Rücksetzleitung.

Die Datenbits werden den untersten angeschlossenen Eingangspins des Decoders entnommen. Die Anzahl der Datenleitungen des Eingangssignals muss nicht den gesamten vom Decoder unterstützten Umfang abdecken. Nicht angeschlossene Datenleitungen gelten als niedrig.

Typische Anwendungsfälle: D3/D2/D1/D0 (und CLK) an einen 4-Bit-Bus anschließen. D7 und D6 anschließen, um die beiden höchstwertigen Bits eines 8-Bit-Busses zu beobachten (und 8-Bit-Werte statt nur 2-Bit-Werte angezeigt zu bekommen).

Ist eine Taktflanke angegeben, werden die Datenleitungen zu diesem Zeitpunkt abgetastet. Ohne Taktangabe wird jeder Wechsel auf einer der Datenleitungen angezeigt, was je nach Eingangsdaten unübersichtlich werden kann.

Ein weiteres Signal kann optional den Zeitraum festlegen, in dem das Bitmuster der Datenleitungen interpretiert wird. Typische Anwendungsfälle sind Rücksetz-, Auswahl- oder Freigabesignale, die mit der Datenkommunikation des Busses zusammenhängen. Dieses optionale Signal kann außerdem die Synchronisation auf breitere Nutzdaten verbessern, die sich über mehrere Buszyklen erstrecken (Multiplexing).
''',
    },
    'ru_RU': {
        'desc': 'Универсальная параллельная синхронная шина.',
        'longname': 'параллельная синхронная шина',
        'doc': '''
Этот декодер протокола может декодировать синхронные параллельные шины с различным числом битов данных (каналов), с необязательной линией тактового сигнала и необязательной линией выбора, разрешения или сброса.

Биты данных берутся с самых младших подключённых входных выводов декодера. Число линий данных входного сигнала не обязано покрывать весь поддерживаемый декодером диапазон. Неподключённые линии данных считаются находящимися в низком уровне.

Типичные примеры применения: подключить D3/D2/D1/D0 (и CLK) к 4-битной шине; подключить D7 и D6, чтобы наблюдать два старших бита 8-битной шины (и видеть 8-битные значения, а не только 2-битные).

Если задан фронт тактового сигнала, линии данных опрашиваются по нему. Без указания тактового сигнала показывается каждое изменение любой из линий данных, что в зависимости от входных данных может выглядеть перегруженно.

Ещё один сигнал может задавать интервал времени, в пределах которого интерпретируется битовый шаблон линий данных. Типичные применения — сигналы сброса, выбора или разрешения, связанные с обменом данными по шине. Этот необязательный сигнал также может улучшить синхронизацию с более широкими полезными данными, занимающими несколько циклов шины (мультиплексирование).
''',
    },
    'es_MX': {
        'desc': 'Bus paralelo síncrono genérico.',
        'longname': 'bus paralelo síncrono',
        'doc': '''
Este decodificador de protocolo puede decodificar buses paralelos síncronos con distinto número de bits de datos o canales, con una línea de reloj opcional y una línea de selección, habilitación o reinicio opcional.

Los bits de datos se toman de los pines de entrada conectados más bajos del decodificador. El número de líneas de datos de la señal de entrada no tiene que cubrir toda la cantidad que admite el decodificador. Las líneas de datos no conectadas se consideran a nivel bajo.

Ejemplos de uso habituales: conectar D3/D2/D1/D0 (y CLK) a un bus de 4 bits; conectar D7 y D6 para inspeccionar los dos bits más significativos de un bus de 8 bits (y ver valores de 8 bits en lugar de solo de 2 bits).

Si se indica un flanco de reloj, las líneas de datos se muestrean en ese instante. Sin reloj especificado se muestra cada transición de cualquiera de las líneas de datos, lo que puede resultar confuso según los datos de entrada.

Otra señal puede controlar opcionalmente el intervalo de tiempo en el que se interpreta el patrón de bits de las líneas de datos. Los usos típicos son señales de reinicio, selección o habilitación relacionadas con la comunicación de datos del bus. Esta señal opcional también puede mejorar la sincronización con datos útiles más anchos que abarcan varios ciclos de bus (multiplexación).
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
