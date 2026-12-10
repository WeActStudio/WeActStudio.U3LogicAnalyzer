# 协议解码器说明术语表

解码器面板中显示的说明文字来自各解码器自带的英文原文。本项目为这些文字提供中文、德文、俄文、西班牙文译文，译文写在每个解码器 `__init__.py` 的 `_TEXTS` 中。

本文档是全量翻译的用词依据。译者在动笔前须先按本表确定术语，翻译完成后由脚本逐条核对，出现偏差必须修正，不得静默放过。

## 一、核心术语

| 英文原文 | 中文 | 德文 | 俄文 | 西班牙文 |
|---|---|---|---|---|
| protocol | 协议 | Protokoll | протокол | protocolo |
| protocol decoder | 协议解码器 | Protokoll-Decoder | декодер протокола | decodificador de protocolo |
| decoder | 解码器 | Decoder | декодер | decodificador |
| signal | 信号 | Signal | сигнал | señal |
| signal line | 信号线 | Signalleitung | линия сигнала | línea de señal |
| channel | 通道 | Kanal | канал | canal |
| bus | 总线 | Bus | шина | bus |
| clock | 时钟 | Takt | тактовый сигнал | reloj |
| clock edge | 时钟边沿 | Taktflanke | фронт тактового сигнала | flanco de reloj |
| edge | 边沿 | Flanke | фронт | flanco |
| serial | 串行 | seriell | последовательный | serie |
| parallel | 并行 | parallel | параллельный | paralelo |
| synchronous | 同步 | synchron | синхронный | síncrono |
| asynchronous | 异步 | asynchron | асинхронный | asíncrono |
| interface | 接口 | Schnittstelle | интерфейс | interfaz |
| bus master | 总线主设备 | Bus-Master | ведущее устройство шины | maestro del bus |
| device | 设备 | Gerät | устройство | dispositivo |
| host | 主机 | Host | хост | host |
| packet | 数据包 | Paket | пакет | paquete |
| frame | 帧 | Frame | кадр | trama |
| field | 字段 | Feld | поле | campo |
| command | 命令 | Befehl | команда | comando |
| response | 响应 | Antwort | ответ | respuesta |
| address | 地址 | Adresse | адрес | dirección |
| register | 寄存器 | Register | регистр | registro |
| layer | 层 | Schicht | уровень | capa |
| bit rate / bitrate | 位速率 | Bitrate | битрейт | tasa de bits |
| sample rate | 采样率 | Abtastrate | частота дискретизации | frecuencia de muestreo |
| annotation | 注释 | Anmerkung | аннотация | anotación |
| payload | 有效载荷 | Nutzdaten | полезная нагрузка | carga útil |
| checksum | 校验和 | Prüfsumme | контрольная сумма | suma de verificación |
| CRC | CRC 校验 | CRC-Prüfsumme | контрольная сумма CRC | CRC |
| parity | 校验 | Parität | чётность | paridad |
| start bit | 起始位 | Startbit | стартовый бит | bit de inicio |
| stop bit | 停止位 | Stoppbit | стоповый бит | bit de parada |
| data bit | 数据位 | Datenbit | бит данных | bit de datos |
| master | 主设备 | Master | ведущее устройство | maestro |
| slave | 从设备 | Slave | ведомое устройство | esclavo |
| trigger | 触发 | Trigger | триггер | disparo |
| capture | 采集 | Aufzeichnung | захват | captura |
| logic analyzer | 逻辑分析仪 | Logikanalysator | логический анализатор | analizador lógico |

## 二、翻译规则

1. **不译的内容**：协议名、芯片型号、注册商标、文件扩展名一律保留原文，例如 SPI、I²C、UART、RS232、JTAG、MX25L1605、`.sr`。代码标识符、寄存器名、命令行参数同样保留。
2. **缩写首次出现给全称**：例如 `通用异步收发器（UART）`，之后只写 UART。原文若未给全称，译文不得自行补出。
3. **语域统一**：全部采用自然通顺的书面语，避免口语与翻译腔。中文不使用「搞」「弄」「咱们」这类词，不使用感叹号连用与表情符号。
4. **句式跟随原文**：原文为短句的保持短句，原文为条目式列出的保持条目。不得为了「读起来顺」而合并或拆分段落。
5. **技术事实不得改写**：位数、电平极性、数量、时序关系属于规格说明，译文与原文必须逐项对应；原文有歧义时按字面译，并在提交说明中标注 `【需确认项】`。
6. **不臆造内容**：原文没有的说明不得添加。原文中指向外部文档的链接与路径保持原样。

## 三、已译范围

| 语言 | 状态 |
|---|---|
| 中文（zh_CN） | 进行中 |
| 德文（de_DE） | 进行中 |
| 俄文（ru_RU） | 进行中 |
| 西班牙文（es_MX） | 进行中 |

上游新增解码器若未提供译文，程序自动回落英文，不会显示空白。
