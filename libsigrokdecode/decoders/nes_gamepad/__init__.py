##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2019 Stephan Thiele <stephan.thiele@mailbox.org>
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
        'desc': 'NES gamepad button states.',
        'longname': 'Nintendo Entertainment System gamepad',
        'doc': '''
This decoder stacks on top of the 'spi' PD and decodes the button states
of an NES gamepad.

The SPI decoder needs to be configured as follows:

Clock polarity = 1
Clock phase    = 0
Bit order      = msb-first
Word size      = 8

Chip-select is not used and must not be assigned to any channel.

Hardware setup is as follows:
        ___
   GND |o     CUP |o o| VCC
 OUT 0 |o o| D3
    D1 |o o| D4
       -----
NES Gamepad Connector

VCC   - Power 5V
GND   - Ground
CUP   - Shift register clock (CLK)
OUT 0 - Shift register latch (optional)
D1    - Gamepad data (MOSI)
D3    - Data (unused)
D4    - Data (unused)

Data pins D3 and D4 are not used by the standard gamepad but
by special controllers like the Nintento Zapper light gun.
''',
    },
    'zh_CN': {
        'desc': 'NES 游戏手柄的按键状态。',
        'longname': '任天堂 NES 游戏手柄',
        'doc': '''
本解码器叠加在「spi」协议解码器之上，用于解码 NES 游戏手柄的按键状态。

SPI 解码器需要按以下方式配置：

时钟极性 = 1
时钟相位 = 0
位序     = 高位在前（msb-first）
字长     = 8

不使用片选，且不得将其分配给任何通道。

硬件连接如下：
        ___
   GND |o     CUP |o o| VCC
 OUT 0 |o o| D3
    D1 |o o| D4
       -----
NES Gamepad Connector

VCC   - 电源 5V
GND   - 地
CUP   - 移位寄存器时钟（CLK）
OUT 0 - 移位寄存器锁存（可选）
D1    - 游戏手柄数据（MOSI）
D3    - 数据（未使用）
D4    - 数据（未使用）

标准游戏手柄不使用 D3、D4 两根数据线，它们供 Nintento Zapper 光枪等特殊控制器使用。
''',
    },
    'de_DE': {
        'desc': 'Tastenzustände des NES-Gamepads.',
        'longname': 'Nintendo-Entertainment-System-Gamepad',
        'doc': '''
Dieser Decoder arbeitet auf dem 'spi'-Protokoll-Decoder und dekodiert die Tastenzustände eines NES-Gamepads.

Der SPI-Decoder muss wie folgt eingestellt werden:

Clock polarity = 1
Clock phase    = 0
Bit order      = msb-first
Word size      = 8

Chip-Select wird nicht verwendet und darf keinem Kanal zugeordnet werden.

Der Hardware-Aufbau sieht so aus:
        ___
   GND |o     CUP |o o| VCC
 OUT 0 |o o| D3
    D1 |o o| D4
       -----
NES Gamepad Connector

VCC   - Versorgung 5 V
GND   - Masse
CUP   - Takt des Schieberegisters (CLK)
OUT 0 - Latch des Schieberegisters (optional)
D1    - Gamepad-Daten (MOSI)
D3    - Daten (ungenutzt)
D4    - Daten (ungenutzt)

Die Datenpins D3 und D4 werden vom Standard-Gamepad nicht genutzt, sondern von speziellen Controllern wie der Nintento Zapper-Lichtpistole.
''',
    },
    'ru_RU': {
        'desc': 'Состояния кнопок геймпада NES.',
        'longname': 'геймпад Nintendo Entertainment System',
        'doc': '''
Этот декодер работает поверх декодера протокола «spi» и декодирует состояния кнопок геймпада NES.

Декодер SPI нужно настроить так:

Clock polarity = 1
Clock phase    = 0
Bit order      = msb-first
Word size      = 8

Выбор микросхемы не используется и не должен назначаться ни одному каналу.

Подключение выполняется так:
        ___
   GND |o     CUP |o o| VCC
 OUT 0 |o o| D3
    D1 |o o| D4
       -----
NES Gamepad Connector

VCC   - питание 5 В
GND   - земля
CUP   - тактовый сигнал сдвигового регистра (CLK)
OUT 0 - защёлка сдвигового регистра (необязательно)
D1    - данные геймпада (MOSI)
D3    - данные (не используется)
D4    - данные (не используется)

Выводы данных D3 и D4 стандартный геймпад не использует — их применяют особые контроллеры, например световой пистолет Nintento Zapper.
''',
    },
    'es_MX': {
        'desc': 'Estados de los botones del mando de NES.',
        'longname': 'mando de Nintendo Entertainment System',
        'doc': '''
Este decodificador se apila sobre el decodificador de protocolo «spi» y decodifica los estados de los botones de un mando de NES.

El decodificador SPI debe configurarse así:

Clock polarity = 1
Clock phase    = 0
Bit order      = msb-first
Word size      = 8

No se usa la selección de chip y no debe asignarse a ningún canal.

La conexión física es la siguiente:
        ___
   GND |o     CUP |o o| VCC
 OUT 0 |o o| D3
    D1 |o o| D4
       -----
NES Gamepad Connector

VCC   - alimentación 5 V
GND   - masa
CUP   - reloj del registro de desplazamiento (CLK)
OUT 0 - enganche del registro de desplazamiento (opcional)
D1    - datos del mando (MOSI)
D3    - datos (sin usar)
D4    - datos (sin usar)

Los pines de datos D3 y D4 no los usa el mando estándar, sino controladores especiales como la pistola de luz Nintento Zapper.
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
