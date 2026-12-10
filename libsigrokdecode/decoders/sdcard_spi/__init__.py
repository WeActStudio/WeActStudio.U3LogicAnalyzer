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
        'desc': 'Secure Digital card (SPI mode) low-level protocol.',
        'longname': 'Secure Digital card (SPI mode)',
        'doc': '''
This decoder stacks on top of the 'spi' PD and decodes the SD card
(SPI mode) low-level protocol.

Most SD cards can be accessed via two different protocols/modes: SD mode
or SPI mode.

All SD cards are in SD mode upon powerup. They can be switched to SPI mode
using a special method involving CMD0 (see spec). Once in SPI mode, the mode
can no longer be changed without a power-cycle of the card.

SPI mode properties (differences to SD mode):
 * The 'sdcard_spi' PD stacks on top of the 'spi' PD. This is not possible
   for the 'sdcard_sd' PD, as that protocol is not SPI related at all.
   Hence 'sdcard_spi' and 'sdcard_sd' are two separate PDs.
 * The state machines for SPI mode and SD mode are different.
 * In SPI mode, data transfers are byte-oriented (commands/data are multiples
   of 8 bits, with the CS# pin asserted respectively), unlike SD mode where
   commands/data are bit-oriented with parallel transmission of 1 or 4 bits.
 * While the SPI mode command set has some commands in common with the
   SD mode command set, they are not the same and also not a subset/superset.
   Some commands are only available in SD mode (e.g. CMD2), some only
   in SPI mode (e.g. CMD1).
 * Response types of commands also differ between SD mode and SPI mode.
   E.g. CMD9 has an R2 response in SD mode, but R1 in SPI mode.
 * The commands and functions in SD mode defined after version 2.00 of the
   spec are NOT supported in SPI mode.
 * SPI mode: The selected SD card ALWAYS responds to commands (unlike SD mode).
 * Upon data retrieval problems (read operations) the card will respond with
   an error response (and no data), as opposed to a timeout in SD mode.
 * SPI mode: For every data block sent to the card (write operations) the host
   gets a data response token from the card.
 * SDSC: A data block can be max. one card write block, min. 1 byte.
 * SDHC/SDXC: Block length is fixed to 512. The block length set by CMD16
   is only used for CDM42 (not for memory data transfers). Thus, partial
   read/write operations are disabled in SPI mode.
 * SPI mode: Write protected commands (CMD28, CMD29, CMD30) are not supported.
 * The SD mode state machine is NOT used. All commands that are supported
   in SPI mode are always available.
 * Per default the card is in CRC OFF mode. Exception: CMD0 (which is used to
   switch to SPI mode) needs a valid CRC.
 * The APP_CMD status bit is not available in SPI mode.
 * TODO: Switch function command differences.
 * In SPI mode cards cannot guarantee their speed class (the host should
   assume class 0, no matter what the card indicates).
 * The RCA register is not accessible in SPI mode.
''',
    },
    'zh_CN': {
        'desc': '安全数字卡（SPI 模式）底层协议。',
        'longname': '安全数字卡（SPI 模式）',
        'doc': '''
本解码器叠加在「spi」协议解码器之上，用于解码 SD 卡（SPI 模式）底层协议。

大多数 SD 卡可以通过两种协议／模式访问：SD 模式或 SPI 模式。

所有 SD 卡在上电时都处于 SD 模式。可以通过涉及 CMD0 的特殊方法切换到 SPI 模式（见规范）。一旦进入 SPI 模式，除非给卡重新上电，否则无法再改回。

SPI 模式的特点（与 SD 模式的区别）：
 * 「sdcard_spi」协议解码器叠加在「spi」协议解码器之上。「sdcard_sd」协议解码器做不到这一点，因为它与 SPI 毫无关系。因此「sdcard_spi」与「sdcard_sd」是两个独立的协议解码器。
 * SPI 模式与 SD 模式的状态机不同。
 * SPI 模式下数据传输以字节为单位（命令与数据均为 8 位的整数倍，并相应拉低 CS# 引脚）；SD 模式则以位为单位，按 1 位或 4 位并行传输。
 * SPI 模式的命令集与 SD 模式的命令集有一部分相同，但两者并不等同，也不构成子集或超集关系。有些命令只在 SD 模式下可用（例如 CMD2），有些只在 SPI 模式下可用（例如 CMD1）。
 * 命令的响应类型在两种模式下也不同。例如 CMD9 在 SD 模式下是 R2 响应，在 SPI 模式下是 R1。
 * 规范 2.00 版之后在 SD 模式下定义的命令与功能，SPI 模式一律不支持。
 * SPI 模式：被选中的 SD 卡总是对命令作出响应（SD 模式则不然）。
 * 读操作取出数据出现问题时，卡会返回错误响应（不带数据）；SD 模式下则是超时。
 * SPI 模式：每向卡发送一个数据块（写操作），主机都会收到卡返回的数据响应令牌。
 * SDSC：一个数据块最大为一个卡的写块，最小 1 字节。
 * SDHC/SDXC：块长度固定为 512。由 CMD16 设置的块长度只用于 CDM42，不用于存储器数据传输。因此在 SPI 模式下不支持部分读写操作。
 * SPI 模式：不支持写保护类命令（CMD28、CMD29、CMD30）。
 * 不使用 SD 模式的状态机。SPI 模式下受支持的所有命令始终可用。
 * 默认情况下卡处于 CRC 关闭模式。例外：CMD0（用于切换到 SPI 模式）需要有效的 CRC。
 * SPI 模式下没有 APP_CMD 状态位。
 * 待办：切换功能命令的差异。
 * SPI 模式下卡无法保证其速度等级（无论卡如何标示，主机都应按 class 0 处理）。
 * SPI 模式下无法访问 RCA 寄存器。
''',
    },
    'de_DE': {
        'desc': 'Sicherheits-Digitalkarte (SPI-Modus), Protokoll auf niedriger Ebene.',
        'longname': 'Secure-Digital-Karte (SPI-Modus)',
        'doc': '''
Dieser Decoder arbeitet auf dem 'spi'-Protokoll-Decoder und dekodiert die untere Protokollebene von SD-Karten (SPI-Modus).

Die meisten SD-Karten lassen sich über zwei verschiedene Protokolle bzw. Modi ansprechen: SD-Modus oder SPI-Modus.

Alle SD-Karten befinden sich beim Einschalten im SD-Modus. Über ein besonderes Verfahren mit CMD0 (siehe Spezifikation) lassen sie sich in den SPI-Modus umschalten. Ist der SPI-Modus einmal aktiv, kann er ohne erneutes Einschalten der Karte nicht mehr geändert werden.

Eigenschaften des SPI-Modus (Unterschiede zum SD-Modus):
 * Der 'sdcard_spi'-Protokoll-Decoder arbeitet auf dem 'spi'-Protokoll-Decoder. Für den 'sdcard_sd'-Protokoll-Decoder ist das nicht möglich, da dieses Protokoll nichts mit SPI zu tun hat. Daher sind 'sdcard_spi' und 'sdcard_sd' zwei getrennte Protokoll-Decoder.
 * Die Zustandsautomaten für SPI-Modus und SD-Modus sind unterschiedlich.
 * Im SPI-Modus sind Datenübertragungen byteorientiert (Befehle und Daten sind Vielfache von 8 Bit, wobei CS# jeweils aktiv ist), anders als im SD-Modus, in dem Befehle und Daten bitorientiert mit paralleler Übertragung von 1 oder 4 Bit erfolgen.
 * Der Befehlssatz des SPI-Modus hat zwar einige Befehle mit dem des SD-Modus gemeinsam, ist aber weder gleich noch eine Teil- oder Obermenge. Manche Befehle gibt es nur im SD-Modus (z. B. CMD2), manche nur im SPI-Modus (z. B. CMD1).
 * Auch die Antworttypen der Befehle unterscheiden sich zwischen SD- und SPI-Modus. So hat CMD9 im SD-Modus eine R2-Antwort, im SPI-Modus dagegen R1.
 * Befehle und Funktionen, die ab Version 2.00 der Spezifikation im SD-Modus definiert wurden, werden im SPI-Modus NICHT unterstützt.
 * SPI-Modus: Die ausgewählte SD-Karte antwortet IMMER auf Befehle (anders als im SD-Modus).
 * Bei Problemen beim Abruf von Daten (Leseoperationen) antwortet die Karte mit einer Fehlerantwort (und keinen Daten), im SD-Modus dagegen mit einem Timeout.
 * SPI-Modus: Für jeden an die Karte gesendeten Datenblock (Schreiboperationen) erhält der Host ein Datenantwort-Token von der Karte.
 * SDSC: Ein Datenblock kann höchstens einen Schreibblock der Karte umfassen, mindestens 1 Byte.
 * SDHC/SDXC: Die Blocklänge ist auf 512 festgelegt. Die per CMD16 gesetzte Blocklänge wird nur für CDM42 verwendet (nicht für Speicherdatenübertragungen). Damit sind Teil-Lese- und -Schreiboperationen im SPI-Modus nicht möglich.
 * SPI-Modus: Schreibgeschützte Befehle (CMD28, CMD29, CMD30) werden nicht unterstützt.
 * Der Zustandsautomat des SD-Modus wird NICHT verwendet. Alle im SPI-Modus unterstützten Befehle sind stets verfügbar.
 * Standardmäßig befindet sich die Karte im CRC-OFF-Modus. Ausnahme: CMD0 (zum Umschalten in den SPI-Modus) benötigt eine gültige CRC.
 * Das Statusbit APP_CMD ist im SPI-Modus nicht verfügbar.
 * TODO: Unterschiede bei den Befehlen zur Umschaltfunktion.
 * Im SPI-Modus können Karten ihre Geschwindigkeitsklasse nicht garantieren (der Host sollte von Klasse 0 ausgehen, unabhängig von der Angabe der Karte).
 * Das RCA-Register ist im SPI-Modus nicht zugänglich.
''',
    },
    'ru_RU': {
        'desc': 'Карта Secure Digital (режим SPI), низкоуровневый протокол.',
        'longname': 'карта Secure Digital (режим SPI)',
        'doc': '''
Этот декодер работает поверх декодера протокола «spi» и декодирует низкоуровневый протокол SD-карт (режим SPI).

К большинству SD-карт можно обращаться по двум разным протоколам (режимам): SD или SPI.

При включении питания все SD-карты находятся в режиме SD. Переключить их в режим SPI можно особым способом с помощью CMD0 (см. спецификацию). После перехода в режим SPI изменить его без повторного включения питания карты уже нельзя.

Особенности режима SPI (отличия от режима SD):
 * Декодер протокола «sdcard_spi» работает поверх декодера протокола «spi». Для декодера «sdcard_sd» это невозможно, поскольку тот протокол вообще не связан с SPI. Поэтому «sdcard_spi» и «sdcard_sd» — два отдельных декодера протокола.
 * Конечные автоматы режима SPI и режима SD различаются.
 * В режиме SPI передача данных ориентирована на байты (команды и данные кратны 8 битам, при этом соответствующим образом удерживается вывод CS#), в отличие от режима SD, где команды и данные передаются побитно, параллельно по 1 или 4 линиям.
 * Набор команд режима SPI частично совпадает с набором команд режима SD, но они не совпадают и не являются подмножеством или надмножеством. Некоторые команды доступны только в режиме SD (например, CMD2), некоторые — только в режиме SPI (например, CMD1).
 * Типы ответов на команды также различаются. Например, CMD9 в режиме SD даёт ответ R2, а в режиме SPI — R1.
 * Команды и функции, определённые в режиме SD после версии 2.00 спецификации, в режиме SPI НЕ поддерживаются.
 * Режим SPI: выбранная SD-карта ВСЕГДА отвечает на команды (в отличие от режима SD).
 * При проблемах с получением данных (операции чтения) карта возвращает ответ об ошибке (без данных), тогда как в режиме SD происходит тайм-аут.
 * Режим SPI: на каждый отправленный карте блок данных (операции записи) хост получает от карты токен ответа на данные.
 * SDSC: блок данных — не более одного блока записи карты, минимум 1 байт.
 * SDHC/SDXC: длина блока фиксирована и равна 512. Длина блока, заданная CMD16, используется только для CDM42 (но не для передачи данных памяти). Таким образом, частичные операции чтения и записи в режиме SPI недоступны.
 * Режим SPI: команды защиты от записи (CMD28, CMD29, CMD30) не поддерживаются.
 * Конечный автомат режима SD НЕ используется. Все команды, поддерживаемые в режиме SPI, доступны всегда.
 * По умолчанию карта находится в режиме CRC OFF. Исключение: для CMD0 (переключение в режим SPI) требуется корректная CRC.
 * Бит состояния APP_CMD в режиме SPI недоступен.
 * TODO: различия команд функции переключения.
 * В режиме SPI карты не могут гарантировать свой класс скорости (хост должен исходить из класса 0 независимо от того, что указывает карта).
 * Регистр RCA в режиме SPI недоступен.
''',
    },
    'es_MX': {
        'desc': 'Tarjeta Secure Digital (modo SPI), protocolo de bajo nivel.',
        'longname': 'tarjeta Secure Digital (modo SPI)',
        'doc': '''
Este decodificador se apila sobre el decodificador de protocolo «spi» y decodifica el protocolo de bajo nivel de las tarjetas SD (modo SPI).

La mayoría de las tarjetas SD se pueden usar con dos protocolos o modos distintos: modo SD o modo SPI.

Todas las tarjetas SD están en modo SD al encenderse. Se pueden pasar a modo SPI mediante un método especial con CMD0 (véase la especificación). Una vez en modo SPI, ya no se puede cambiar sin volver a alimentar la tarjeta.

Propiedades del modo SPI (diferencias con el modo SD):
 * El decodificador de protocolo «sdcard_spi» se apila sobre el decodificador de protocolo «spi». El decodificador «sdcard_sd» no puede hacerlo, ya que ese protocolo no tiene relación con SPI. Por eso «sdcard_spi» y «sdcard_sd» son dos decodificadores de protocolo distintos.
 * Las máquinas de estados del modo SPI y del modo SD son distintas.
 * En modo SPI las transferencias de datos son orientadas a bytes (los comandos y los datos son múltiplos de 8 bits, con el pin CS# activo en cada caso), a diferencia del modo SD, donde los comandos y datos son orientados a bits con transmisión paralela de 1 o 4 bits.
 * El conjunto de comandos del modo SPI tiene algunos comandos en común con el del modo SD, pero no son iguales ni uno es subconjunto o superconjunto del otro. Algunos comandos solo existen en modo SD (por ejemplo CMD2) y otros solo en modo SPI (por ejemplo CMD1).
 * Los tipos de respuesta de los comandos también difieren entre el modo SD y el modo SPI. Por ejemplo, CMD9 tiene respuesta R2 en modo SD, pero R1 en modo SPI.
 * Los comandos y funciones definidos en modo SD a partir de la versión 2.00 de la especificación NO se admiten en modo SPI.
 * Modo SPI: la tarjeta SD seleccionada SIEMPRE responde a los comandos (a diferencia del modo SD).
 * Ante problemas al obtener datos (operaciones de lectura), la tarjeta responde con una respuesta de error (y sin datos), en lugar de un tiempo de espera agotado como en modo SD.
 * Modo SPI: por cada bloque de datos enviado a la tarjeta (operaciones de escritura), el host recibe de la tarjeta un token de respuesta de datos.
 * SDSC: un bloque de datos puede ser como máximo un bloque de escritura de la tarjeta, y como mínimo 1 byte.
 * SDHC/SDXC: la longitud de bloque está fijada en 512. La longitud de bloque fijada por CMD16 solo se usa para CDM42 (no para transferencias de datos de memoria). Por tanto, en modo SPI no se admiten operaciones parciales de lectura y escritura.
 * Modo SPI: no se admiten los comandos de protección contra escritura (CMD28, CMD29, CMD30).
 * NO se usa la máquina de estados del modo SD. Todos los comandos admitidos en modo SPI están siempre disponibles.
 * De forma predeterminada la tarjeta está en modo CRC OFF. Excepción: CMD0 (que se usa para pasar a modo SPI) necesita una CRC válida.
 * El bit de estado APP_CMD no está disponible en modo SPI.
 * Pendiente: diferencias de los comandos de función de conmutación.
 * En modo SPI las tarjetas no pueden garantizar su clase de velocidad (el host debe suponer clase 0, independientemente de lo que indique la tarjeta).
 * El registro RCA no es accesible en modo SPI.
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
