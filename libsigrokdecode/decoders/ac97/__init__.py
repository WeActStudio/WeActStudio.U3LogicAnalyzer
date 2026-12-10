##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2017 Gerhard Sittig <gerhard.sittig@gmx.net>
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
        'desc': 'Audio and modem control for PC systems.',
        'longname': 'Audio Codec \'97',
        'doc': '''
AC'97 (Audio Codec '97) is a protocol for audio and modem I/O functionality
in mainstream PC systems.

AC'97 communicates full duplex data (SDATA_IN, SDATA_OUT), where bits
are clocked by the BIT_CLK and frames are signalled by the SYNC signals.
A low active RESET# line completes the set of signals.

Frames repeat at a nominal frequency of 48kHz, and consist of 256 bits
each. One 16bit slot contains management information, twelve 20bit slots
follow which carry data for three management and nine audio/modem channels.
Optionally two slots of one frame can get combined for higher resolution
on fewer channels, or double data rate.

Details:
http://download.intel.com/support/motherboards/desktop/sb/ac97_r23.pdf
''',
    },
    'zh_CN': {
        'desc': '用于个人计算机系统的音频与调制解调器控制。',
        'longname': '音频编解码器 \'97',
        'doc': '''
AC'97（Audio Codec '97）是主流个人计算机系统中用于音频与调制解调器输入输出的协议。

AC'97 传输全双工数据（SDATA_IN、SDATA_OUT），位由 BIT_CLK 采样，帧由 SYNC 信号标识。低电平有效的 RESET# 线补全了这组信号。

各帧以 48 kHz 的标称频率重复出现，每帧由 256 位组成。其中一个 16 位时隙承载管理信息，其后的十二个 20 位时隙承载三路管理与九路音频／调制解调器通道的数据。也可以将同一帧中的两个时隙合并，以较少的通道换取更高的分辨率，或用于双倍数据速率。

详情：
http://download.intel.com/support/motherboards/desktop/sb/ac97_r23.pdf
''',
    },
    'de_DE': {
        'desc': 'Audio- und Modemsteuerung für PC-Systeme.',
        'longname': 'Audio-Codec \'97',
        'doc': '''
AC'97 (Audio Codec '97) ist ein Protokoll für Audio- und Modem-Ein-/Ausgabefunktionen in gängigen PC-Systemen.

AC'97 überträgt Vollduplexdaten (SDATA_IN, SDATA_OUT), wobei die Bits mit BIT_CLK getaktet und Frames durch die SYNC-Signale angezeigt werden. Eine aktiv niedrige RESET#-Leitung vervollständigt den Signalsatz.

Frames wiederholen sich mit einer Nennfrequenz von 48 kHz und bestehen aus jeweils 256 Bit. Ein 16-Bit-Slot enthält Verwaltungsinformationen, danach folgen zwölf 20-Bit-Slots mit Daten für drei Verwaltungs- und neun Audio-/Modem-Kanäle. Optional lassen sich zwei Slots eines Frames für höhere Auflösung bei weniger Kanälen oder für doppelte Datenrate zusammenfassen.

Details:
http://download.intel.com/support/motherboards/desktop/sb/ac97_r23.pdf
''',
    },
    'ru_RU': {
        'desc': 'Управление звуком и модемом в системах ПК.',
        'longname': 'аудиокодек \'97',
        'doc': '''
AC'97 (Audio Codec '97) — протокол аудио- и модемного ввода-вывода в распространённых системах ПК.

AC'97 передаёт данные в дуплексном режиме (SDATA_IN, SDATA_OUT): биты тактируются сигналом BIT_CLK, а кадры обозначаются сигналами SYNC. Набор сигналов дополняет линия RESET#, активная при низком уровне.

Кадры повторяются с номинальной частотой 48 кГц и состоят из 256 бит. Один 16-битный слот содержит управляющую информацию, за ним следуют двенадцать 20-битных слотов с данными для трёх управляющих и девяти аудио-/модемных каналов. При необходимости два слота одного кадра можно объединить для повышения разрешения при меньшем числе каналов либо для удвоенной скорости передачи.

Подробности:
http://download.intel.com/support/motherboards/desktop/sb/ac97_r23.pdf
''',
    },
    'es_MX': {
        'desc': 'Control de audio y módem para sistemas PC.',
        'longname': 'códec de audio \'97',
        'doc': '''
AC'97 (Audio Codec '97) es un protocolo para las funciones de entrada y salida de audio y módem en los sistemas PC habituales.

AC'97 transmite datos en dúplex completo (SDATA_IN, SDATA_OUT), en el que los bits se sincronizan con BIT_CLK y las tramas se señalizan con las señales SYNC. Una línea RESET# activa a nivel bajo completa el conjunto de señales.

Las tramas se repiten con una frecuencia nominal de 48 kHz y constan de 256 bits cada una. Una ranura de 16 bits contiene información de gestión y a continuación siguen doce ranuras de 20 bits con datos para tres canales de gestión y nueve de audio/módem. Opcionalmente se pueden combinar dos ranuras de una trama para obtener mayor resolución en menos canales o para duplicar la tasa de datos.

Detalles:
http://download.intel.com/support/motherboards/desktop/sb/ac97_r23.pdf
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
