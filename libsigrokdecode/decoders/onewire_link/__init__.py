##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2012 Uwe Hermann <uwe@hermann-uwe.de>
## Copyright (C) 2017 Kevin Redon <kingkevin@cuvoodoo.info>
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
        'desc': 'Bidirectional, half-duplex, asynchronous serial bus.',
        'longname': '1-Wire serial communication bus (link layer)',
        'doc': '''
This protocol decoder handles the 1-Wire link layer.

The 1-Wire protocol enables bidirectional communication over a single wire
(and ground) between a single master and one or multiple slaves. The protocol
is layered:

 - Link layer (reset, presence detection, reading/writing bits)
 - Network layer (skip/search/match device ROM addresses)
 - Transport layer (transport data between 1-Wire master and device)

Sample rate:
A sufficiently high samplerate is required to properly detect all the elements
of the protocol. A lower samplerate can be used if the master does not use
overdrive communication speed. The following minimal values should be used:

 - overdrive available: 2MHz minimum, 5MHz suggested
 - overdrive not available: 400kHz minimum, 1MHz suggested

Channels:
1-Wire requires a single signal, but some master implementations might have a
separate signal used to deliver power to the bus during temperature conversion
as an example.

 - owr (1-Wire signal line)

Options:
1-Wire is an asynchronous protocol with fixed timing values, so the decoder
must know the samplerate.
Two speeds are available: normal and overdrive. The decoder detects when
switching speed, but the user can set which to start decoding with:

 - overdrive (to decode starting with overdrive speed)
''',
    },
    'zh_CN': {
        'desc': '双向、半双工、异步串行总线。',
        'longname': '1-Wire 串行通信总线（链路层）',
        'doc': '''
本协议解码器处理 1-Wire 链路层。

1-Wire 协议可以在单根导线（与地线）上，实现单个主机与一个或多个从机之间的双向通信。该协议分层如下：

 - 链路层（复位、存在检测、读写位）
 - 网络层（跳过／搜索／匹配器件 ROM 地址）
 - 传输层（在 1-Wire 主机与器件之间传输数据）

采样率：
要正确识别该协议的全部要素，需要足够高的采样率。如果主机不使用高速（overdrive）通信速率，可以采用较低的采样率。建议使用以下最低值：

 - 支持高速模式：最低 2 MHz，建议 5 MHz
 - 不支持高速模式：最低 400 kHz，建议 1 MHz

通道：
1-Wire 只需要一根信号线，但某些主机实现可能另有一根信号线，用于例如温度转换期间向总线供电。

 - owr（1-Wire 信号线）

选项：
1-Wire 是定时值固定的异步协议，因此解码器必须知道采样率。
有两种速率可选：常规与高速。解码器会自动检测速率切换，但可以由用户设定起始解码所用的速率：

 - overdrive（以高速模式开始解码）
''',
    },
    'de_DE': {
        'desc': 'Bidirektionaler asynchroner Serienbus im Halbduplex.',
        'longname': '1-Wire-Serienbus (Sicherungsschicht)',
        'doc': '''
Dieser Protokoll-Decoder behandelt die 1-Wire-Sicherungsschicht.

Das 1-Wire-Protokoll ermöglicht bidirektionale Kommunikation über eine einzige Leitung (und Masse) zwischen einem Master und einem oder mehreren Slaves. Das Protokoll ist geschichtet:

 - Sicherungsschicht (Reset, Presence-Erkennung, Lesen/Schreiben von Bits)
 - Vermittlungsschicht (ROM-Adressen von Geräten überspringen/suchen/abgleichen)
 - Transportschicht (Datenübertragung zwischen 1-Wire-Master und Gerät)

Abtastrate:
Eine ausreichend hohe Abtastrate ist nötig, um alle Elemente des Protokolls sicher zu erkennen. Eine niedrigere Abtastrate genügt, wenn der Master die Overdrive-Geschwindigkeit nicht nutzt. Folgende Mindestwerte sollten verwendet werden:

 - Overdrive verfügbar: mindestens 2 MHz, empfohlen 5 MHz
 - Overdrive nicht verfügbar: mindestens 400 kHz, empfohlen 1 MHz

Kanäle:
1-Wire benötigt ein einziges Signal; manche Master-Implementierungen haben jedoch ein separates Signal, um den Bus etwa während der Temperaturumwandlung mit Strom zu versorgen.

 - owr (1-Wire-Signalleitung)

Optionen:
1-Wire ist ein asynchrones Protokoll mit festen Zeitwerten, daher muss der Decoder die Abtastrate kennen.
Es gibt zwei Geschwindigkeiten: normal und Overdrive. Der Decoder erkennt den Geschwindigkeitswechsel, der Benutzer kann jedoch festlegen, mit welcher die Dekodierung beginnt:

 - overdrive (Dekodierung mit Overdrive-Geschwindigkeit beginnen)
''',
    },
    'ru_RU': {
        'desc': 'Двунаправленная полудуплексная асинхронная последовательная шина.',
        'longname': 'последовательная шина 1-Wire (канальный уровень)',
        'doc': '''
Этот декодер протокола обрабатывает канальный уровень 1-Wire.

Протокол 1-Wire обеспечивает двунаправленную связь по одному проводу (и общему проводу) между одним ведущим и одним или несколькими ведомыми. Протокол имеет уровни:

 - канальный (сброс, обнаружение присутствия, чтение и запись битов)
 - сетевой (пропуск, поиск и сопоставление ROM-адресов устройств)
 - транспортный (передача данных между ведущим 1-Wire и устройством)

Частота дискретизации:
Для надёжного распознавания всех элементов протокола нужна достаточно высокая частота дискретизации. Более низкая допустима, если ведущий не использует повышенную скорость (overdrive). Следует применять следующие минимальные значения:

 - overdrive доступен: не ниже 2 МГц, рекомендуется 5 МГц
 - overdrive недоступен: не ниже 400 кГц, рекомендуется 1 МГц

Каналы:
1-Wire требует одного сигнала, но в некоторых реализациях ведущего есть отдельный сигнал для подачи питания на шину, например во время преобразования температуры.

 - owr (линия сигнала 1-Wire)

Параметры:
1-Wire — асинхронный протокол с фиксированными временными значениями, поэтому декодер должен знать частоту дискретизации.
Доступны две скорости: обычная и overdrive. Декодер определяет момент переключения скорости, но пользователь может задать, с какой начинать декодирование:

 - overdrive (начинать декодирование на скорости overdrive)
''',
    },
    'es_MX': {
        'desc': 'Bus serie asíncrono bidireccional y semidúplex.',
        'longname': 'bus serie 1-Wire (capa de enlace)',
        'doc': '''
Este decodificador de protocolo trata la capa de enlace de 1-Wire.

El protocolo 1-Wire permite la comunicación bidireccional por un solo hilo (y masa) entre un maestro y uno o varios esclavos. El protocolo está por capas:

 - capa de enlace (reinicio, detección de presencia, lectura y escritura de bits)
 - capa de red (omitir, buscar y comparar direcciones ROM de dispositivos)
 - capa de transporte (transporte de datos entre el maestro 1-Wire y el dispositivo)

Frecuencia de muestreo:
Se necesita una frecuencia de muestreo suficientemente alta para detectar correctamente todos los elementos del protocolo. Basta una frecuencia menor si el maestro no usa la velocidad overdrive. Deben usarse estos valores mínimos:

 - overdrive disponible: 2 MHz como mínimo, 5 MHz recomendado
 - overdrive no disponible: 400 kHz como mínimo, 1 MHz recomendado

Canales:
1-Wire requiere una única señal, pero algunas implementaciones de maestro incluyen una señal aparte para alimentar el bus durante, por ejemplo, la conversión de temperatura.

 - owr (línea de señal 1-Wire)

Opciones:
1-Wire es un protocolo asíncrono con valores de tiempo fijos, por lo que el decodificador debe conocer la frecuencia de muestreo.
Hay dos velocidades: normal y overdrive. El decodificador detecta el cambio de velocidad, pero el usuario puede fijar con cuál empezar a decodificar:

 - overdrive (empezar a decodificar con velocidad overdrive)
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
