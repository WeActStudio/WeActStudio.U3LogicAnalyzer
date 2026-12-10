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
        'desc': 'Guess the bitrate/baudrate of a UART (or other) protocol.',
        'longname': 'Guess bitrate/baudrate',
        'doc': '''
This protocol decoder tries to guess the bitrate / baudrate of the
communication on the specified channel.

Typically this will be used to guess / detect the baudrate used in a UART
communication snippet, but it could also be used to guess bitrates of certain
other protocols or buses.

It should be noted that this is nothing more than a simple guess / heuristic,
and that there are various cases in practice where the detection of the
bitrate or baudrate will not necessarily have the expected result.

The precision of the estimated bitrate / baudrate will also depend on the
samplerate used to sample the respective channel. For good results it is
recommended to use a logic analyzer samplerate that is much higher than
the expected bitrate/baudrate that might be used on the channel.

The last annotation emitted by the decoder will be the best bitrate guess.
''',
    },
    'zh_CN': {
        'desc': '推测 UART（或其他）协议的位速率／波特率。',
        'longname': '位速率与波特率估算',
        'doc': '''
本协议解码器尝试推测指定通道上通信的位速率／波特率。

典型用途是推测或检测 UART 通信片段中使用的波特率，但也可以用来推测其他协议或总线的位速率。

需要说明的是，这只是简单的推测与经验判断，实践中存在多种情形，位速率或波特率的检测结果未必符合预期。

估算值的精度还取决于采样相应通道时使用的采样率。为取得良好结果，建议逻辑分析仪的采样率远高于通道上可能使用的位速率／波特率。

解码器最后输出的一条注释即为最佳的位速率推测值。
''',
    },
    'de_DE': {
        'desc': 'Schätzt Bitrate/Baudrate eines UART- (oder anderen) Protokolls.',
        'longname': 'Bitrate- und Baudrate-Schätzung',
        'doc': '''
Dieser Protokoll-Decoder versucht, die Bitrate bzw. Baudrate der Kommunikation auf dem angegebenen Kanal zu schätzen.

Üblicherweise dient das dazu, die Baudrate eines UART-Kommunikationsabschnitts zu schätzen oder zu erkennen; es lassen sich aber auch Bitraten bestimmter anderer Protokolle oder Busse schätzen.

Es sei darauf hingewiesen, dass dies nicht mehr als eine einfache Schätzung bzw. Heuristik ist und dass es in der Praxis zahlreiche Fälle gibt, in denen die Erkennung der Bitrate oder Baudrate nicht das erwartete Ergebnis liefert.

Die Genauigkeit der geschätzten Bitrate hängt außerdem von der Abtastrate ab, mit der der jeweilige Kanal abgetastet wird. Für gute Ergebnisse sollte die Abtastrate des Logikanalysators deutlich über der auf dem Kanal zu erwartenden Bitrate liegen.

Die letzte vom Decoder ausgegebene Anmerkung ist die beste Bitratenschätzung.
''',
    },
    'ru_RU': {
        'desc': 'Оценка битрейта (скорости в бодах) протокола UART или другого.',
        'longname': 'оценка битрейта и скорости в бодах',
        'doc': '''
Этот декодер протокола пытается оценить битрейт (скорость в бодах) обмена по указанному каналу.

Обычно его применяют для оценки или определения скорости в бодах в фрагменте обмена UART, но им можно оценивать и битрейт некоторых других протоколов и шин.

Следует учитывать, что это не более чем простая оценка (эвристика), и на практике встречается немало случаев, когда определение битрейта или скорости в бодах не даёт ожидаемого результата.

Точность оценки зависит и от частоты дискретизации, с которой опрашивается соответствующий канал. Для хорошего результата рекомендуется выбирать частоту дискретизации логического анализатора значительно выше ожидаемого битрейта на канале.

Последняя аннотация, выданная декодером, и есть наилучшая оценка битрейта.
''',
    },
    'es_MX': {
        'desc': 'Estima la tasa de bits (baudios) de un protocolo UART u otro.',
        'longname': 'estimación de tasa de bits y baudios',
        'doc': '''
Este decodificador de protocolo intenta estimar la tasa de bits o de baudios de la comunicación en el canal indicado.

Normalmente se usa para estimar o detectar la velocidad en baudios de un fragmento de comunicación UART, pero también puede servir para estimar la tasa de bits de otros protocolos o buses.

Conviene señalar que esto no es más que una estimación sencilla, una heurística, y que en la práctica hay diversos casos en los que la detección de la tasa de bits o de baudios no arroja el resultado esperado.

La precisión de la estimación también depende de la frecuencia de muestreo empleada en el canal correspondiente. Para obtener buenos resultados se recomienda una frecuencia de muestreo del analizador lógico muy superior a la tasa de bits esperada en el canal.

La última anotación que emite el decodificador es la mejor estimación de la tasa de bits.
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
