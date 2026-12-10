##
## This file is part of the libsigrokdecode project.
##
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
        'desc': '3-wire, half-duplex, synchronous serial bus.',
        'longname': 'Microwire',
        'doc': '''
Microwire is a 3-wire half-duplex synchronous serial communication protocol.

Originally from National Semiconductor, it is often used in EEPROM chips with
device specific commands on top of the bit stream.

Channels:

 - CS: chip select, active high
 - SK: clock line, for the synchronous communication (idle low)
 - SI: slave data input, output by the master and parsed by the selected slave
       on rising edge of clock line (idle low)
 - SO: slave data output, output by the selected slave and changed on rising
       edge of clock line, or goes from low to high when ready during status
       check (idle high impedance)

The channel names might vary from chip to chip but the underlying function is
the same.
''',
    },
    'zh_CN': {
        'desc': '三线、半双工、同步串行总线。',
        'doc': '''
Microwire 是一种三线半双工同步串行通信协议。

它源自 National Semiconductor，常用于 EEPROM 芯片，在位流之上再叠加器件专用命令。

通道：

 - CS：片选，高电平有效
 - SK：时钟线，用于同步通信（空闲时为低电平）
 - SI：从机数据输入，由主机输出，由被选中的从机在时钟线上升沿解析（空闲时为低电平）
 - SO：从机数据输出，由被选中的从机输出并在时钟线上升沿改变；状态检查期间就绪时由低变高（空闲时为高阻）

通道名称在不同芯片上可能不同，但底层功能相同。
''',
    },
    'de_DE': {
        'desc': 'Dreidraht-Synchron-Serienbus im Halbduplex.',
        'doc': '''
Microwire ist ein dreidrahtiger synchroner serieller Kommunikationsprotokoll im Halbduplex.

Es stammt von National Semiconductor und wird häufig in EEPROM-Chips verwendet, wobei gerätespezifische Befehle auf den Bitstrom aufsetzen.

Kanäle:

 - CS: Chip-Select, aktiv hoch
 - SK: Taktleitung für die synchrone Kommunikation (im Ruhezustand niedrig)
 - SI: Dateneingang des Slaves, vom Master ausgegeben und vom ausgewählten Slave mit der steigenden Taktflanke übernommen (im Ruhezustand niedrig)
 - SO: Datenausgang des Slaves, vom ausgewählten Slave ausgegeben und mit der steigenden Taktflanke geändert; geht bei der Statusabfrage von niedrig nach hoch, sobald bereit (im Ruhezustand hochohmig)

Die Kanalnamen können von Chip zu Chip abweichen, die zugrunde liegende Funktion ist jedoch dieselbe.
''',
    },
    'ru_RU': {
        'desc': 'Трёхпроводная полудуплексная синхронная последовательная шина.',
        'doc': '''
Microwire — трёхпроводной полудуплексный синхронный последовательный протокол связи.

Он появился в National Semiconductor и часто применяется в микросхемах EEPROM, где поверх битового потока передаются команды конкретного устройства.

Каналы:

 - CS: выбор микросхемы, активный высокий уровень
 - SK: линия тактового сигнала для синхронной связи (в покое низкий уровень)
 - SI: вход данных ведомого, выдаётся ведущим и принимается выбранным ведомым по возрастающему фронту тактового сигнала (в покое низкий уровень)
 - SO: выход данных ведомого, выдаётся выбранным ведомым и меняется по возрастающему фронту тактового сигнала; при проверке состояния переходит из низкого в высокий, когда готов (в покое высокий импеданс)

Названия каналов у разных микросхем могут отличаться, но функция остаётся той же.
''',
    },
    'es_MX': {
        'desc': 'Bus serie síncrono de tres hilos y semidúplex.',
        'doc': '''
Microwire es un protocolo de comunicación serie síncrono, de tres hilos y semidúplex.

Procede de National Semiconductor y se usa con frecuencia en chips EEPROM, con comandos específicos del dispositivo por encima del flujo de bits.

Canales:

 - CS: selección de chip, activo a nivel alto
 - SK: línea de reloj para la comunicación síncrona (en reposo a nivel bajo)
 - SI: entrada de datos del esclavo, la genera el maestro y la interpreta el esclavo seleccionado en el flanco de subida del reloj (en reposo a nivel bajo)
 - SO: salida de datos del esclavo, la genera el esclavo seleccionado y cambia en el flanco de subida del reloj; pasa de bajo a alto cuando está listo durante la comprobación de estado (en reposo en alta impedancia)

Los nombres de los canales pueden variar de un chip a otro, pero la función subyacente es la misma.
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
