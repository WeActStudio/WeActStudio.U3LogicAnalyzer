##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2015 Stefan Brüns <stefan.bruens@rwth-aachen.de>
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
        'desc': 'USB (low-speed/full-speed) transaction/request protocol.',
        'longname': 'Universal Serial Bus (LS/FS) transaction/request',
        'doc': '''
This decoder stacks on top of the 'usb_packet' PD and decodes the USB
(low-speed and full-speed) transactions.

Transactions and requests are tracked per device address and endpoint.

Tracking of CONTROL requests is quite accurate, as these always start with
a SETUP token and are completed by an IN or OUT transaction, the status
packet. All transactions during the DATA stage are combined.

For BULK and INTERRUPT requests, each transaction starts with an IN or OUT
request, and is considered completed after the first transaction containing
data has been ACKed. Normally a request is only completed after a short or
zero length packet, but this would require knowledge about the max packet
size of an endpoint.

All INTERRUPT requests are treated as BULK requests, as on the link layer
both are identical.

The PCAP binary output contains 'SUBMIT' and 'COMPLETE' records. For
CONTROL request, the SUBMIT contains the SETUP request, the data is
either contained in the SUBMIT (Host-to-Device) or the COMPLETE
(Device-to-Host) record.

Details:
https://en.wikipedia.org/wiki/USB
http://www.usb.org/developers/docs/
''',
    },
    'zh_CN': {
        'desc': 'USB（低速／全速）事务与请求协议。',
        'longname': '通用串行总线（低速与全速）事务与请求',
        'doc': '''
本解码器叠加在「usb_packet」协议解码器之上，用于解码 USB（低速与全速）事务。

事务与请求按设备地址与端点分别跟踪。

CONTROL 请求的跟踪相当准确，因为它们总是以 SETUP 令牌开始，并以 IN 或 OUT 事务（状态包）结束。DATA 阶段的所有事务会被合并。

对于 BULK 与 INTERRUPT 请求，每个事务以 IN 或 OUT 请求开始，并在第一个携带数据且被 ACK 的事务之后视为完成。通常请求要等到短包或零长度包之后才算完成，但这需要知道端点的最大包长。

所有 INTERRUPT 请求都按 BULK 请求处理，因为在链路层两者完全相同。

PCAP 二进制输出包含 SUBMIT 与 COMPLETE 记录。对于 CONTROL 请求，SUBMIT 记录包含 SETUP 请求，数据则要么在 SUBMIT 记录中（主机到设备），要么在 COMPLETE 记录中（设备到主机）。

详情：
https://en.wikipedia.org/wiki/USB
http://www.usb.org/developers/docs/
''',
    },
    'de_DE': {
        'desc': 'USB-Transaktions- und Anforderungsprotokoll (Low Speed/Full Speed).',
        'longname': 'Universal Serial Bus (LS/FS), Transaktion und Anforderung',
        'doc': '''
Dieser Decoder arbeitet auf dem 'usb_packet'-Protokoll-Decoder und dekodiert die USB-Transaktionen (Low Speed und Full Speed).

Transaktionen und Anforderungen werden je Geräteadresse und Endpunkt verfolgt.

Die Verfolgung von CONTROL-Anforderungen ist recht genau, da diese stets mit einem SETUP-Token beginnen und mit einer IN- oder OUT-Transaktion, dem Statuspaket, abgeschlossen werden. Alle Transaktionen der DATA-Phase werden zusammengefasst.

Bei BULK- und INTERRUPT-Anforderungen beginnt jede Transaktion mit einer IN- oder OUT-Anforderung und gilt als abgeschlossen, sobald die erste Transaktion mit Daten mit ACK bestätigt wurde. Normalerweise ist eine Anforderung erst nach einem kurzen oder einem Paket der Länge null abgeschlossen, dafür müsste jedoch die maximale Paketgröße eines Endpunkts bekannt sein.

Alle INTERRUPT-Anforderungen werden wie BULK-Anforderungen behandelt, da beide auf der Verbindungsschicht identisch sind.

Die binäre PCAP-Ausgabe enthält Datensätze vom Typ 'SUBMIT' und 'COMPLETE'. Bei einer CONTROL-Anforderung enthält SUBMIT die SETUP-Anforderung; die Daten stehen entweder im SUBMIT-Datensatz (Host zu Gerät) oder im COMPLETE-Datensatz (Gerät zu Host).

Details:
https://en.wikipedia.org/wiki/USB
http://www.usb.org/developers/docs/
''',
    },
    'ru_RU': {
        'desc': 'Протокол транзакций и запросов USB (низкая и полная скорость).',
        'longname': 'универсальная последовательная шина (LS/FS), транзакция и запрос',
        'doc': '''
Этот декодер работает поверх декодера протокола «usb_packet» и декодирует транзакции USB (низкая и полная скорость).

Транзакции и запросы отслеживаются отдельно по адресу устройства и конечной точке.

Отслеживание запросов CONTROL довольно точное, поскольку они всегда начинаются с маркера SETUP и завершаются транзакцией IN или OUT — пакетом состояния. Все транзакции этапа DATA объединяются.

Для запросов BULK и INTERRUPT каждая транзакция начинается с запроса IN или OUT и считается завершённой после первой транзакции с данными, получившей ACK. Обычно запрос завершается только после короткого пакета или пакета нулевой длины, но для этого нужно знать максимальный размер пакета конечной точки.

Все запросы INTERRUPT обрабатываются как запросы BULK, поскольку на канальном уровне они идентичны.

Двоичный вывод PCAP содержит записи 'SUBMIT' и 'COMPLETE'. Для запроса CONTROL запись SUBMIT содержит запрос SETUP, а данные находятся либо в записи SUBMIT (от хоста к устройству), либо в записи COMPLETE (от устройства к хосту).

Подробности:
https://en.wikipedia.org/wiki/USB
http://www.usb.org/developers/docs/
''',
    },
    'es_MX': {
        'desc': 'Protocolo de transacciones y peticiones USB (baja velocidad y velocidad completa).',
        'longname': 'bus serie universal (LS/FS), transacción y petición',
        'doc': '''
Este decodificador se apila sobre el decodificador de protocolo «usb_packet» y decodifica las transacciones USB (baja velocidad y velocidad completa).

Las transacciones y peticiones se siguen por dirección de dispositivo y por punto final.

El seguimiento de las peticiones CONTROL es bastante exacto, ya que siempre empiezan con un token SETUP y terminan con una transacción IN u OUT, el paquete de estado. Todas las transacciones de la etapa DATA se combinan.

En las peticiones BULK e INTERRUPT, cada transacción empieza con una petición IN u OUT y se considera completada tras la primera transacción con datos que recibe ACK. Normalmente una petición solo se completa tras un paquete corto o de longitud cero, pero eso exigiría conocer el tamaño máximo de paquete de un punto final.

Todas las peticiones INTERRUPT se tratan como peticiones BULK, ya que en la capa de enlace son idénticas.

La salida binaria PCAP contiene registros 'SUBMIT' y 'COMPLETE'. En una petición CONTROL, SUBMIT contiene la petición SETUP y los datos están o bien en el registro SUBMIT (de host a dispositivo) o en el registro COMPLETE (de dispositivo a host).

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
