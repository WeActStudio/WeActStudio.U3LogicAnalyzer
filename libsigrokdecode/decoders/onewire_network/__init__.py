##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2012 Uwe Hermann <uwe@hermann-uwe.de>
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
        'longname': '1-Wire serial communication bus (network layer)',
        'doc': '''
This decoder stacks on top of the 'onewire_link' PD and decodes the
1-Wire protocol (network layer).

The 1-Wire protocol enables bidirectional communication over a single wire
(and ground) between a single master and one or multiple slaves. The protocol
is layered:

 - Link layer (reset, presence detection, reading/writing bits)
 - Network layer (skip/search/match device ROM addresses)
 - Transport layer (transport data between 1-Wire master and device)

Network layer:

The following link layer annotations are shown:

 - RESET/PRESENCE True/False
   The event is marked from the signal negative edge to the end of the reset
   high period. It is also reported if there are any devices attached to the
   bus.

The following network layer annotations are shown:

 - ROM command <val> <name>
   The requested ROM command is displayed as an 8bit hex value and by name.
 - ROM <val>
   The 64bit value of the addressed device is displayed:
   Family code (1 byte) + serial number (6 bytes) + CRC (1 byte)
 - Data <val>
   Data intended for the transport layer is displayed as an 8bit hex value.

TODO:
 - Add CRC checks, to see if there were communication errors on the wire.
 - Add reporting original/complement address values from the search algorithm.
''',
    },
    'zh_CN': {
        'desc': '双向、半双工、异步串行总线。',
        'longname': '1-Wire 串行通信总线（网络层）',
        'doc': '''
本解码器叠加在「onewire_link」协议解码器之上，用于解码 1-Wire 协议的网络层。

1-Wire 协议可以在单根导线（与地线）上，实现单个主机与一个或多个从机之间的双向通信。该协议分层如下：

 - 链路层（复位、存在检测、读写位）
 - 网络层（跳过／搜索／匹配器件 ROM 地址）
 - 传输层（在 1-Wire 主机与器件之间传输数据）

网络层：

会显示以下链路层注释：

 - RESET/PRESENCE True/False
   该事件从信号的下降沿标记到复位高电平期的结束。若总线挂有器件，也会一并报告。

会显示以下网络层注释：

 - ROM command <val> <name>
   所请求的 ROM 命令以 8 位十六进制值与名称显示。
 - ROM <val>
   显示被寻址器件的 64 位值：家族码（1 字节）+ 序列号（6 字节）+ CRC（1 字节）
 - Data <val>
   发往传输层的数据以 8 位十六进制值显示。

待办：
 - 增加 CRC 校验，以判断线路上是否存在通信错误。
 - 增加对搜索算法中原始地址与补码地址的报告。
''',
    },
    'de_DE': {
        'desc': 'Bidirektionaler asynchroner Serienbus im Halbduplex.',
        'longname': '1-Wire-Serienbus (Vermittlungsschicht)',
        'doc': '''
Dieser Decoder arbeitet auf dem 'onewire_link'-Protokoll-Decoder und dekodiert die Vermittlungsschicht des 1-Wire-Protokolls.

Das 1-Wire-Protokoll ermöglicht bidirektionale Kommunikation über eine einzige Leitung (und Masse) zwischen einem Master und einem oder mehreren Slaves. Das Protokoll ist geschichtet:

 - Sicherungsschicht (Reset, Presence-Erkennung, Lesen/Schreiben von Bits)
 - Vermittlungsschicht (ROM-Adressen von Geräten überspringen/suchen/abgleichen)
 - Transportschicht (Datenübertragung zwischen 1-Wire-Master und Gerät)

Vermittlungsschicht:

Folgende Anmerkungen der Sicherungsschicht werden angezeigt:

 - RESET/PRESENCE True/False
   Das Ereignis wird von der fallenden Signalflanke bis zum Ende der Reset-Hochphase markiert. Es wird außerdem gemeldet, ob Geräte am Bus hängen.

Folgende Anmerkungen der Vermittlungsschicht werden angezeigt:

 - ROM command <val> <name>
   Der angeforderte ROM-Befehl wird als 8-Bit-Hexwert und mit Namen angezeigt.
 - ROM <val>
   Der 64-Bit-Wert des adressierten Geräts wird angezeigt: Familiencode (1 Byte) + Seriennummer (6 Byte) + CRC (1 Byte)
 - Data <val>
   Für die Transportschicht bestimmte Daten werden als 8-Bit-Hexwert angezeigt.

TODO:
 - CRC-Prüfungen ergänzen, um Übertragungsfehler auf der Leitung zu erkennen.
 - Original- und Komplementadresswerte aus dem Suchalgorithmus melden.
''',
    },
    'ru_RU': {
        'desc': 'Двунаправленная полудуплексная асинхронная последовательная шина.',
        'longname': 'последовательная шина 1-Wire (сетевой уровень)',
        'doc': '''
Этот декодер работает поверх декодера протокола «onewire_link» и декодирует сетевой уровень протокола 1-Wire.

Протокол 1-Wire обеспечивает двунаправленную связь по одному проводу (и общему проводу) между одним ведущим и одним или несколькими ведомыми. Протокол имеет уровни:

 - канальный (сброс, обнаружение присутствия, чтение и запись битов)
 - сетевой (пропуск, поиск и сопоставление ROM-адресов устройств)
 - транспортный (передача данных между ведущим 1-Wire и устройством)

Сетевой уровень:

Отображаются следующие аннотации канального уровня:

 - RESET/PRESENCE True/False
   Событие отмечается от ниспадающего фронта сигнала до конца высокого уровня сброса. Также сообщается, подключены ли к шине устройства.

Отображаются следующие аннотации сетевого уровня:

 - ROM command <val> <name>
   Запрошенная команда ROM показывается 8-битным шестнадцатеричным значением и названием.
 - ROM <val>
   64-битное значение адресуемого устройства: код семейства (1 байт) + серийный номер (6 байт) + CRC (1 байт)
 - Data <val>
   Данные, предназначенные транспортному уровню, показываются 8-битным шестнадцатеричным значением.

TODO:
 - Добавить проверку CRC, чтобы обнаруживать ошибки связи на линии.
 - Выводить исходные и дополняющие значения адреса из алгоритма поиска.
''',
    },
    'es_MX': {
        'desc': 'Bus serie asíncrono bidireccional y semidúplex.',
        'longname': 'bus serie 1-Wire (capa de red)',
        'doc': '''
Este decodificador se apila sobre el decodificador de protocolo «onewire_link» y decodifica la capa de red del protocolo 1-Wire.

El protocolo 1-Wire permite la comunicación bidireccional por un solo hilo (y masa) entre un maestro y uno o varios esclavos. El protocolo está por capas:

 - capa de enlace (reinicio, detección de presencia, lectura y escritura de bits)
 - capa de red (omitir, buscar y comparar direcciones ROM de dispositivos)
 - capa de transporte (transporte de datos entre el maestro 1-Wire y el dispositivo)

Capa de red:

Se muestran las siguientes anotaciones de la capa de enlace:

 - RESET/PRESENCE True/False
   El evento se marca desde el flanco de bajada de la señal hasta el final del periodo alto de reinicio. También se informa de si hay dispositivos conectados al bus.

Se muestran las siguientes anotaciones de la capa de red:

 - ROM command <val> <name>
   El comando ROM solicitado se muestra como valor hexadecimal de 8 bits y por su nombre.
 - ROM <val>
   Se muestra el valor de 64 bits del dispositivo direccionado: código de familia (1 byte) + número de serie (6 bytes) + CRC (1 byte)
 - Data <val>
   Los datos destinados a la capa de transporte se muestran como valor hexadecimal de 8 bits.

Pendiente:
 - Añadir comprobaciones CRC para detectar errores de comunicación en el hilo.
 - Informar de los valores de dirección original y complemento del algoritmo de búsqueda.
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
