##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2016 Gerhard Sittig <gerhard.sittig@gmx.net>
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
        'desc': 'Atmel ATxmega Program and Debug Interface (PDI) protocol.',
        'longname': 'Atmel Program and Debug Interface',
        'doc': '''
PDI (Program and Debug Interface) is an Atmel proprietary interface for
external programming and on-chip debugging of the device.

See the Atmel Application Note AVR1612 "PDI programming driver" and the
"Program and Debug Interface" section in the Xmega A manual for details.

The protocol uses two pins: the RESET pin and one dedicated DATA pin.
The RESET pin provides a clock, the DATA pin communicates serial frames
with a start bit, eight data bits, an even parity bit, and two stop bits.
Data communication is bidirectional and half duplex, the device will
provide response data after reception of a respective request.

Protocol frames communicate opcodes and their arguments, which provides
random and sequential access to the device's address space. By accessing
the registers of internal peripherals, especially the NVM controller,
it's possible to identify the device, read from and write to several
kinds of memory (signature rows, fuses and lock bits, internal flash and
EEPROM, memory mapped peripherals), and to control execution of software
on the device.
''',
    },
    'zh_CN': {
        'desc': 'Atmel ATxmega 编程与调试接口（PDI）协议。',
        'longname': 'Atmel 编程与调试接口',
        'doc': '''
PDI（编程与调试接口）是 Atmel 的专有接口，用于对器件进行外部编程与片上调试。

详见 Atmel 应用笔记 AVR1612《PDI programming driver》，以及 Xmega A 手册中的「Program and Debug Interface」一节。

该协议使用两个引脚：RESET 引脚和一根专用 DATA 引脚。RESET 引脚提供时钟，DATA 引脚传输串行帧，帧内依次为一位起始位、八位数据位、一位偶校验位和两位停止位。数据通信为双向半双工，器件在收到相应请求后返回响应数据。

协议帧传输操作码及其参数，从而可以随机或顺序访问器件的地址空间。通过访问内部外设的寄存器，特别是 NVM 控制器，可以识别器件、读写多种存储器（签名行、熔丝位与锁定位、内部闪存与 EEPROM、内存映射外设），并控制器件上软件的执行。
''',
    },
    'de_DE': {
        'desc': 'Program- und Debug-Interface (PDI) von Atmel ATxmega.',
        'longname': 'Atmel-Programmier- und Debug-Schnittstelle',
        'doc': '''
PDI (Program and Debug Interface) ist eine proprietäre Schnittstelle von Atmel zur externen Programmierung und zum On-Chip-Debugging des Geräts.

Einzelheiten finden sich im Atmel Application Note AVR1612 "PDI programming driver" und im Abschnitt "Program and Debug Interface" des Xmega-A-Handbuchs.

Das Protokoll nutzt zwei Pins: den RESET-Pin und einen eigenen DATA-Pin. Der RESET-Pin liefert den Takt, der DATA-Pin überträgt serielle Frames mit einem Startbit, acht Datenbits, einem Geradheitsprüfbit und zwei Stoppbits. Die Datenkommunikation ist bidirektional und halbduplex; das Gerät liefert Antwortdaten, nachdem es die jeweilige Anforderung empfangen hat.

Die Frames übertragen Opcodes und deren Argumente und ermöglichen damit wahlfreien und sequenziellen Zugriff auf den Adressraum des Geräts. Über die Register interner Peripherie, insbesondere des NVM-Controllers, lässt sich das Gerät identifizieren, es lassen sich verschiedene Speicherarten lesen und schreiben (Signaturzeilen, Fuses und Lockbits, interner Flash und EEPROM, speicherkartierte Peripherie) und die Ausführung von Software auf dem Gerät steuern.
''',
    },
    'ru_RU': {
        'desc': 'Протокол интерфейса программирования и отладки (PDI) Atmel ATxmega.',
        'longname': 'интерфейс программирования и отладки Atmel',
        'doc': '''
PDI (Program and Debug Interface) — собственный интерфейс Atmel для внешнего программирования и внутрисхемной отладки устройства.

Подробности см. в примечании Atmel Application Note AVR1612 «PDI programming driver» и в разделе «Program and Debug Interface» руководства Xmega A.

Протокол использует два вывода: вывод RESET и отдельный вывод DATA. Вывод RESET служит источником тактового сигнала, вывод DATA передаёт последовательные кадры: стартовый бит, восемь бит данных, бит контроля чётности и два стоповых бита. Обмен данными двунаправленный, полудуплексный: устройство выдаёт ответные данные после приёма соответствующего запроса.

Кадры протокола передают коды операций и их аргументы, что обеспечивает произвольный и последовательный доступ к адресному пространству устройства. Обращаясь к регистрам внутренних периферийных блоков, прежде всего контроллера NVM, можно определить устройство, читать и записывать различные виды памяти (строки подписи, предохранители и биты блокировки, внутреннюю флеш-память и EEPROM, периферию с отображением в память) и управлять выполнением программы на устройстве.
''',
    },
    'es_MX': {
        'desc': 'Protocolo de la interfaz de programación y depuración (PDI) de Atmel ATxmega.',
        'longname': 'interfaz de programación y depuración de Atmel',
        'doc': '''
PDI (Program and Debug Interface) es una interfaz propietaria de Atmel para la programación externa y la depuración en chip del dispositivo.

Para más detalles, véase la nota de aplicación de Atmel AVR1612 «PDI programming driver» y la sección «Program and Debug Interface» del manual de la familia Xmega A.

El protocolo utiliza dos pines: el pin RESET y un pin DATA dedicado. El pin RESET proporciona el reloj y el pin DATA comunica tramas serie con un bit de inicio, ocho bits de datos, un bit de paridad par y dos bits de parada. La comunicación de datos es bidireccional y semidúplex: el dispositivo devuelve datos de respuesta tras recibir la petición correspondiente.

Las tramas del protocolo transportan códigos de operación y sus argumentos, lo que permite el acceso aleatorio y secuencial al espacio de direcciones del dispositivo. Accediendo a los registros de los periféricos internos, en especial al controlador NVM, es posible identificar el dispositivo, leer y escribir varios tipos de memoria (filas de firma, fusibles y bits de bloqueo, memoria flash interna y EEPROM, periféricos mapeados en memoria) y controlar la ejecución del software en el dispositivo.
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
