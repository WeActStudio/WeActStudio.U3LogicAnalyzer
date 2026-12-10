##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2020 Tomas Mudrunka <harvie@github>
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
        'desc': 'Protocol of cheap generic digital calipers.',
        'longname': 'Digital calipers',
        'doc': '''
This decoder interprets the digital output of cheap generic calipers
(usually made in China), and shows the measured value in millimeters
or inches.

Notice that these devices often communicate on voltage levels below
3.3V and may require additional circuitry to capture the signal.

This decoder does not work for calipers using the Digimatic protocol
(eg. Mitutoyo and similar brands).

For more information see:
http://www.shumatech.com/support/chinese_scales.htm
https://www.instructables.com/id/Reading-Digital-Callipers-with-an-Arduino-USB/
''',
    },
    'zh_CN': {
        'desc': '通用廉价数显卡尺的协议。',
        'longname': '数显卡尺',
        'doc': '''
本解码器解析通用廉价卡尺（通常为中国制造）的数字输出，并以毫米或英寸显示测量值。

请注意，这类器件通常工作于低于 3.3 V 的电平，采集信号可能需要额外的外围电路。

使用 Digimatic 协议的卡尺（例如 Mitutoyo 及类似品牌）不受本解码器支持。

更多信息参见：
http://www.shumatech.com/support/chinese_scales.htm
https://www.instructables.com/id/Reading-Digital-Callipers-with-an-Arduino-USB/
''',
    },
    'de_DE': {
        'desc': 'Protokoll günstiger digitaler Messschieber.',
        'longname': 'Digitale Messschieber',
        'doc': '''
Dieser Decoder interpretiert die digitale Ausgabe günstiger Standard-Messschieber (üblicherweise in China gefertigt) und zeigt den Messwert in Millimetern oder Zoll an.

Beachten Sie, dass diese Geräte häufig mit Pegeln unter 3,3 V arbeiten und die Signalerfassung zusätzliche Beschaltung erfordern kann.

Für Messschieber mit dem Digimatic-Protokoll (z. B. Mitutoyo und ähnliche Marken) ist dieser Decoder nicht geeignet.

Weitere Informationen:
http://www.shumatech.com/support/chinese_scales.htm
https://www.instructables.com/id/Reading-Digital-Callipers-with-an-Arduino-USB/
''',
    },
    'ru_RU': {
        'desc': 'Протокол недорогих цифровых штангенциркулей.',
        'longname': 'цифровые штангенциркули',
        'doc': '''
Этот декодер интерпретирует цифровой выход недорогих штангенциркулей (обычно китайского производства) и показывает измеренное значение в миллиметрах или дюймах.

Учтите, что такие устройства часто работают при уровнях ниже 3,3 В, и для захвата сигнала может потребоваться дополнительная схема.

Для штангенциркулей с протоколом Digimatic (например, Mitutoyo и подобных марок) этот декодер не подходит.

Дополнительная информация:
http://www.shumatech.com/support/chinese_scales.htm
https://www.instructables.com/id/Reading-Digital-Callipers-with-an-Arduino-USB/
''',
    },
    'es_MX': {
        'desc': 'Protocolo de calibradores digitales genéricos de bajo costo.',
        'longname': 'calibradores digitales',
        'doc': '''
Este decodificador interpreta la salida digital de calibradores genéricos de bajo costo (habitualmente fabricados en China) y muestra el valor medido en milímetros o pulgadas.

Tenga en cuenta que estos dispositivos suelen comunicarse con niveles por debajo de 3,3 V y pueden requerir circuitería adicional para capturar la señal.

Este decodificador no sirve para calibradores que usan el protocolo Digimatic (por ejemplo, Mitutoyo y marcas similares).

Para más información, véase:
http://www.shumatech.com/support/chinese_scales.htm
https://www.instructables.com/id/Reading-Digital-Callipers-with-an-Arduino-USB/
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
