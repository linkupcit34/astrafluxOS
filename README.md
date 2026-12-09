# AstraFlux OS
**A**stra **Fl**ux **O**pen **S**tructure **U**nified **X** — *динамичная, открытая, структурированная, минималистичная операционная система с графической оболочкой, написанная на C + ASM*

**Текущая версия:** `0.4.0`

**Репозиторий:** https://github.com/linkupcit34/astrafluxOS

<p align="center">
  <img src="docs/logo_outline.svg" width="250"/>
</p>

**[🕒 Список изменений](CHANGELOG.md)**

**📄 [Документация](docs/README.md)**

## 🎯 Источники вдохновения (GitHub)

Для создания красивой анимированной графической оболочки можно взять за основу следующие открытые проекты:

| Проект | Описание | Ссылка |
|--------|----------|--------|
| ToaruOS | Полноценная ОС с графической оболочкой, оконным менеджером и приложениями на C | https://github.com/klange/toaruos |
| SerenityOS | ОС с классическим GUI, собственным веб-браузером и темной темой | https://github.com/SerenityOS/serenity |
| Haiku | Наследие BeOS с отполированным интерфейсом и графическим сервером | https://github.com/haiku/haiku |
| KolibriOS | Минималистичная ОС на ассемблере с графическим интерфейсом | https://github.com/kolibrios |
| MenuetOS | ОС на чистом ассемблере с GUI | https://github.com/kolibrios/menuetos |
| RedoxOS | ОС на Rust с микроядерной архитектурой и графическим сервером Orbital | https://github.com/redox-os/redox |

Эти проекты можно использовать как reference для отрисовки окон, анимаций, виджетов и тем оформления.

## ⚡️ Основные возможности
- Загрузчик GRUB
- Счётчик тиков
- Регистрация и обработка прерываний
- API через системные вызовы
- Удобное добавление драйверов
- Драйвер PCI
- Поиск и идентификация устройств
- Поиск подходящего драйвера для устройства
- Графический режим VGA (320x200x256)
- Драйвер мыши PS/2
- Оконная система с отрисовкой окон
- Рабочий стол с панелью задач
- Графические системные вызовы (рисование пикселей, линий, прямоугольников)
- Приложения: терминал, файловый менеджер, текстовый редактор, настройки

## 🖥️ GTAFic Core — Графическая оболочка уровня Windows (Ubuntu-стиль)

Отдельная папка `gtafic core/` содержит полноценную графическую оболочку:

- **Ядро GUI** — окна с заголовками, границы, фокус, z-порядок
- **Оконный менеджер** — перетаскивание окон, декорации, тени
- **Система тем** — Ubuntu (по умолчанию), Windows, Dark
- **Панель задач** — кнопка меню, индикаторы рабочих столов, статус
- **Лаунчер приложений** — выезжающее меню с иконками
- **Виджеты** — кнопки, метки, панели с состояниями normal/hovered/pressed
- **Анимация** — плавные переходы (linear, ease-in, ease-out, ease-in-out)
- **Приложения** — файловый менеджер, терминал

Файлы: `gtafic core/gta_core.c`, `gtafic core/gta_shell.c`, `gtafic core/theme/`, `gtafic core/wm/`, `gtafic core/desktop/`, `gtafic core/apps/`


## 🌳 Структура проекта
- [src/](src/) -
  здесь хранится исходный код ОС
  - [src/api/](src/api/) - 
  API
- [src/drivers/](src/drivers/) - драйвера
  - [src/drivers/display/](src/drivers/display/) - драйвер VGA текстового режима
  - [src/drivers/gfx/](src/drivers/gfx/) - драйвер VGA графического режима (320x200x256)
  - [src/drivers/mouse/](src/drivers/mouse/) - драйвер мыши PS/2
  - [src/drivers/keyboard/](src/drivers/keyboard/) - драйвер клавиатуры PS/2
  - [src/drivers/ata/](src/drivers/ata/) - драйвер ATA диска
  - [src/drivers/ata_drive/](src/drivers/ata_drive/) - драйвер диска
  - [src/drivers/pit/](src/drivers/pit/) - драйвер таймера PIT
  - [src/drivers/pci/](src/drivers/pci/) - драйвер PCI
  - [src/drivers/mbr/](src/drivers/mbr/) - драйвер MBR
  - [src/drivers/fat/](src/drivers/fat/) - драйвер FAT12
- [src/kernel/](src/kernel/) - точка входа, инструменты ядра
  - [src/kernel/gui_manager/](src/kernel/gui_manager/) - менеджер графического интерфейса
- [src/libs/](src/libs/) - вспомогательные библиотеки
  - [src/libs/window.c](src/libs/window.c) - библиотека окон
  - [src/libs/gui.c](src/libs/gui.c) - библиотека графического интерфейса

- [programs/](programs/) - исходный код программ ОС
  - [programs/terminal/](programs/terminal/) - терминал
  - [programs/file_manager/](programs/file_manager/) - файловый менеджер
  - [programs/text_editor/](programs/text_editor/) - текстовый редактор
  - [programs/settings/](programs/settings/) - настройки

- [docs/](docs/) - 
  документация

- [iso/](iso/) -
  здесь хранится конфигурация для загрузчика GRUB

## 🚀 Как запустить ОС
1. Установка зависимостей: `make nasm xorriso qemu-system grub-pc-bin mtools`
2. Скачивание компилятора: [i386-elf-7.5.0-Linux-x86_64.tar.xz](https://newos.org/toolchains/i386-elf-7.5.0-Linux-x86_64.tar.xz)
3. Распаковка скачанного архива: `tar -xf toolchain/dists/i386-elf*.tar.xz`
4. Добавить путь до распакованного компилятора в PATH: `export PATH=$PATH:<ПУТЬ_ДО_КОМПИЛЯТОРА>/i386-elf*/bin/`
5. Перезайти в сессию
6. Компиляция ядра и запуск: `make` (в корне проекта)
