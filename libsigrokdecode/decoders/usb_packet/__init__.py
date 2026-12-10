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
        'desc': 'USB (low-speed and full-speed) packet protocol.',
        'longname': 'Universal Serial Bus (LS/FS) packet',
        'doc': '''
This decoder stacks on top of the 'usb_signalling' PD and decodes the USB
(low-speed and full-speed) packet protocol.

Protocol layer (USB spec, chapter 8):

Bit/byte ordering: Bits are sent onto the bus LSB-first. Multibyte fields
are transmitted in little-endian order (i.e., LSB to MSB).

SYNC field: All packets begin with a SYNC field (8 bits).

Packet field format: Packets start with an SOP (Start Of Packet) delimiter
that is part of the SYNC field, and end with an EOP (End Of Packet).

PID: A PID (packet identifier) follows the SYNC field of every packet. A PID
consists of a 4-bit packet type field, and a 4 bit check field.
The check field is the one's complement of the packet type field.

Details:
https://en.wikipedia.org/wiki/USB
http://www.usb.org/developers/docs/
''',
    },
    'zh_CN': {
        'desc': 'USB（低速与全速）数据包协议。',
        'longname': '通用串行总线（低速与全速）数据包',
        'doc': '''
本解码器叠加在「usb_signalling」协议解码器之上，用于解码 USB（低速与全速）数据包协议。

协议层（USB 规范第 8 章）：

位／字节顺序：位按低位在前的方式发送到总线上。多字节字段按小端顺序传输（即从最低有效字节到最高有效字节）。

SYNC 字段：所有数据包都以一个 SYNC 字段（8 位）开头。

数据包字段格式：数据包以 SOP（包起始）定界符开头，它是 SYNC 字段的一部分；以 EOP（包结束）结尾。

PID：每个数据包的 SYNC 字段之后是一个 PID（包标识符）。PID 由 4 位包类型字段和 4 位校验字段组成，校验字段是包类型字段的按位取反。

详情：
https://en.wikipedia.org/wiki/USB
http://www.usb.org/developers/docs/
''',
    },
    'de_DE': {
        'desc': 'USB-Paketprotokoll (Low Speed und Full Speed).',
        'longname': 'Universal Serial Bus (LS/FS), Paket',
        'doc': '''
Dieser Decoder arbeitet auf dem 'usb_signalling'-Protokoll-Decoder und dekodiert das USB-Paketprotokoll (Low Speed und Full Speed).

Protokollschicht (USB-Spezifikation, Kapitel 8):

Bit- und Byte-Reihenfolge: Die Bits werden mit dem niederwertigsten Bit zuerst auf den Bus gesendet. Mehrbyte-Felder werden in Little-Endian-Reihenfolge übertragen (d. h. vom niederwertigsten zum höchstwertigen Byte).

SYNC-Feld: Alle Pakete beginnen mit einem SYNC-Feld (8 Bit).

Format der Paketfelder: Pakete beginnen mit einem SOP-Begrenzer (Start Of Packet), der Teil des SYNC-Felds ist, und enden mit einem EOP (End Of Packet).

PID: Auf das SYNC-Feld jedes Pakets folgt eine PID (Paketkennung). Eine PID besteht aus einem 4-Bit-Pakettypfeld und einem 4-Bit-Prüffeld. Das Prüffeld ist das Einerkomplement des Pakettypfelds.

Details:
https://en.wikipedia.org/wiki/USB
http://www.usb.org/developers/docs/
''',
    },
    'ru_RU': {
        'desc': 'Протокол пакетов USB (низкая и полная скорость).',
        'longname': 'универсальная последовательная шина (LS/FS), пакет',
        'doc': '''
Этот декодер работает поверх декодера протокола «usb_signalling» и декодирует протокол пакетов USB (низкая и полная скорость).

Уровень протокола (спецификация USB, глава 8):

Порядок битов и байтов: биты передаются в шину младшим битом вперёд. Многобайтовые поля передаются в порядке little-endian (то есть от младшего байта к старшему).

Поле SYNC: все пакеты начинаются с поля SYNC (8 бит).

Формат полей пакета: пакеты начинаются с разделителя SOP (Start Of Packet), который входит в поле SYNC, и заканчиваются EOP (End Of Packet).

PID: за полем SYNC каждого пакета следует PID (идентификатор пакета). PID состоит из 4-битного поля типа пакета и 4-битного проверочного поля. Проверочное поле является побитовым дополнением поля типа пакета.

Подробности:
https://en.wikipedia.org/wiki/USB
http://www.usb.org/developers/docs/
''',
    },
    'es_MX': {
        'desc': 'Protocolo de paquetes USB (baja velocidad y velocidad completa).',
        'longname': 'bus serie universal (LS/FS), paquete',
        'doc': '''
Este decodificador se apila sobre el decodificador de protocolo «usb_signalling» y decodifica el protocolo de paquetes USB (baja velocidad y velocidad completa).

Capa de protocolo (especificación USB, capítulo 8):

Orden de bits y bytes: los bits se envían al bus con el menos significativo primero. Los campos de varios bytes se transmiten en orden little-endian (es decir, del byte menos significativo al más significativo).

Campo SYNC: todos los paquetes comienzan con un campo SYNC (8 bits).

Formato de los campos del paquete: los paquetes empiezan con un delimitador SOP (Start Of Packet) que forma parte del campo SYNC y terminan con un EOP (End Of Packet).

PID: tras el campo SYNC de cada paquete viene un PID (identificador de paquete). Un PID consta de un campo de tipo de paquete de 4 bits y un campo de comprobación de 4 bits. El campo de comprobación es el complemento a uno del campo de tipo de paquete.

Detalles:
https://en.wikipedia.org/wiki/USB
http://www.usb.org/developers/docs/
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
