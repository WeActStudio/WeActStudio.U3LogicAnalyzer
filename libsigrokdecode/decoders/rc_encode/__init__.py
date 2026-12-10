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
        'desc': 'PT22x2/HX22x2/SC52x2 and xx1527 remote control encoder protocol.',
        'longname': 'Remote control encoder',
        'doc': '''
This PD decodes the remote control protocol which is frequently used
within key fobs and power socket remotes.

They contain encoding chips like the PT2262 which converts the button
pressed and address settings into a series of pulses which is then
transmitted over whatever frequency and modulation that the designer
chooses. These devices operate at a number of frequencies including 433MHz.

This PD should also decode the HX2262 and SC5262 which are equivalents, as
well as the 2272 variants of these ICs. Support for the EV1527, RT1527, FP1527
and HS1527 is also present.

The decoder can additionaly decoding the Maplin L95AR remote control and will
turn the received signal into which button was pressed and what the address
code DIP switches are set to.
Please contact the sigrok team if you want decoding for further remote
controls to be added.
''',
    },
    'zh_CN': {
        'desc': 'PT22x2/HX22x2/SC52x2 与 xx1527 遥控编码协议。',
        'longname': '遥控编码器',
        'doc': '''
本协议解码器用于解码钥匙遥控器与插座遥控器中常见的遥控协议。

这类器件内含 PT2262 之类的编码芯片，把按键状态与地址设定转换为一系列脉冲，再按设计者选定的频率与调制方式发射。它们的工作频率有多种，其中包括 433 MHz。

本协议解码器也可以解码与之等效的 HX2262 与 SC5262，以及这些芯片的 2272 系列型号。此外还支持 EV1527、RT1527、FP1527 与 HS1527。

解码器还可以解码 Maplin L95AR 遥控器，把收到的信号转换为按下了哪个按键、地址码拨码开关处于何种状态。
如需增加对其他遥控器的解码，请联系 sigrok 团队。
''',
    },
    'de_DE': {
        'desc': 'PT22x2/HX22x2/SC52x2 und xx1527, Protokoll für Fernbedienungs-Encoder.',
        'longname': 'Fernbedienungs-Encoder',
        'doc': '''
Dieser Protokoll-Decoder dekodiert das Fernbedienungsprotokoll, das häufig in Schlüsselanhängern und Funksteckdosen zum Einsatz kommt.

Diese Geräte enthalten Encoder-Chips wie den PT2262, der Tastendruck und Adresseinstellung in eine Pulsfolge umsetzt, die anschließend mit der vom Entwickler gewählten Frequenz und Modulation gesendet wird. Die Geräte arbeiten auf verschiedenen Frequenzen, darunter 433 MHz.

Dieser Protokoll-Decoder sollte auch die gleichwertigen HX2262 und SC5262 sowie die 2272-Varianten dieser ICs dekodieren. Unterstützt werden außerdem EV1527, RT1527, FP1527 und HS1527.

Der Decoder kann zusätzlich die Fernbedienung Maplin L95AR dekodieren und aus dem empfangenen Signal ableiten, welche Taste gedrückt wurde und wie die Adress-DIP-Schalter stehen.
Wenn Sie die Dekodierung weiterer Fernbedienungen wünschen, wenden Sie sich bitte an das sigrok-Team.
''',
    },
    'ru_RU': {
        'desc': 'Протокол кодирующих микросхем ПДУ PT22x2/HX22x2/SC52x2 и xx1527.',
        'longname': 'кодировщик дистанционного управления',
        'doc': '''
Этот декодер протокола декодирует протокол дистанционного управления, часто применяемый в брелоках и радиорозетках.

В них стоят кодирующие микросхемы вроде PT2262, которые преобразуют нажатую кнопку и настройку адреса в последовательность импульсов, передаваемую затем на частоте и с модуляцией, выбранными разработчиком. Такие устройства работают на нескольких частотах, в том числе 433 МГц.

Этот декодер протокола должен также декодировать эквивалентные HX2262 и SC5262, а также варианты 2272 этих микросхем. Поддерживаются также EV1527, RT1527, FP1527 и HS1527.

Дополнительно декодер может декодировать пульт Maplin L95AR и определять по принятому сигналу, какая кнопка нажата и в каком положении находятся DIP-переключатели адреса.
Если требуется добавить декодирование других пультов, обратитесь к команде sigrok.
''',
    },
    'es_MX': {
        'desc': 'Protocolo de codificadores de mando a distancia PT22x2/HX22x2/SC52x2 y xx1527.',
        'longname': 'codificador de mando a distancia',
        'doc': '''
Este decodificador de protocolo decodifica el protocolo de mando a distancia que se usa con frecuencia en llaveros y enchufes con mando.

Incorporan chips codificadores como el PT2262, que convierte la pulsación y la configuración de dirección en una serie de pulsos que después se transmiten con la frecuencia y la modulación que elija el diseñador. Estos dispositivos funcionan en varias frecuencias, entre ellas 433 MHz.

Este decodificador de protocolo también debería decodificar los equivalentes HX2262 y SC5262, así como las variantes 2272 de estos CI. También se admite EV1527, RT1527, FP1527 y HS1527.

Además, el decodificador puede decodificar el mando Maplin L95AR y deducir del señal recibida qué botón se pulsó y cómo están los interruptores DIP de dirección.
Si desea que se añada la decodificación de otros mandos, póngase en contacto con el equipo de sigrok.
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
