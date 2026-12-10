##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2014 Johannes Roemer <jroemer@physik.uni-wuerzburg.de>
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
        'desc': 'Aosong AM230x/DHTxx/RHTxx humidity/temperature sensor.',
        'longname': 'Aosong AM230x/DHTxx/RHTxx',
        'doc': '''
This decoder handles the proprietary single wire communication protocol used
by the Aosong AM230x/DHTxx/RHTxx series of digital humidity and temperature
sensors.

Sample rate:
A sample rate of at least 200kHz is recommended to properly detect all the
elements of the protocol.

Options:
The AM230x and DHTxx/RHTxx digital humidity and temperature sensors use the
same single-wire protocol with different encoding of the measured values.
Therefore the option 'device' must be used to properly decode the
communication of the respective sensor.
''',
    },
    'zh_CN': {
        'desc': 'Aosong AM230x/DHTxx/RHTxx 温湿度传感器。',
        'doc': '''
本解码器处理 Aosong AM230x/DHTxx/RHTxx 系列数字温湿度传感器所使用的专有单线通信协议。

采样率：
建议采样率不低于 200 kHz，才能正确识别该协议的全部要素。

选项：
AM230x 与 DHTxx/RHTxx 数字温湿度传感器使用相同的单线协议，但测量值的编码方式不同。因此必须用「device」选项指定器件，才能正确解码相应传感器的通信。
''',
    },
    'de_DE': {
        'desc': 'Aosong AM230x/DHTxx/RHTxx, Feuchte- und Temperatursensor.',
        'doc': '''
Dieser Decoder verarbeitet das proprietäre Eindraht-Kommunikationsprotokoll der digitalen Feuchte- und Temperatursensoren der Serie Aosong AM230x/DHTxx/RHTxx.

Abtastrate:
Es wird eine Abtastrate von mindestens 200 kHz empfohlen, damit alle Elemente des Protokolls sicher erkannt werden.

Optionen:
Die digitalen Feuchte- und Temperatursensoren AM230x und DHTxx/RHTxx verwenden dasselbe Eindraht-Protokoll, kodieren die Messwerte aber unterschiedlich. Deshalb muss die Option 'device' gesetzt werden, um die Kommunikation des jeweiligen Sensors korrekt zu dekodieren.
''',
    },
    'ru_RU': {
        'desc': 'Aosong AM230x/DHTxx/RHTxx, датчик влажности и температуры.',
        'doc': '''
Этот декодер обрабатывает собственный однопроводный протокол связи, который используют цифровые датчики влажности и температуры серии Aosong AM230x/DHTxx/RHTxx.

Частота дискретизации:
Для надёжного распознавания всех элементов протокола рекомендуется частота дискретизации не ниже 200 кГц.

Параметры:
Цифровые датчики влажности и температуры AM230x и DHTxx/RHTxx используют один и тот же однопроводный протокол, но кодируют измеренные значения по-разному. Поэтому для корректного декодирования связи соответствующего датчика необходимо указать параметр «device».
''',
    },
    'es_MX': {
        'desc': 'Aosong AM230x/DHTxx/RHTxx, sensor de humedad y temperatura.',
        'doc': '''
Este decodificador trata el protocolo propietario de un solo hilo que utilizan los sensores digitales de humedad y temperatura de la serie Aosong AM230x/DHTxx/RHTxx.

Frecuencia de muestreo:
Se recomienda una frecuencia de muestreo de al menos 200 kHz para detectar correctamente todos los elementos del protocolo.

Opciones:
Los sensores digitales de humedad y temperatura AM230x y DHTxx/RHTxx usan el mismo protocolo de un solo hilo, pero codifican los valores medidos de forma distinta. Por ello hay que usar la opción «device» para decodificar correctamente la comunicación del sensor correspondiente.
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
