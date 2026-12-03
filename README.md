## Just Cause 3 Console Thingy
This project adds a spawn menu to Just Cause 3 Console Thingy v1.1 by Aaron Kirkham (Aaron K). The project and these changes are distributed under the MIT license. [Original release](https://github.com/aaronkirkham/jc3-console-thingy/releases/tag/v1.1) · [License](LICENSE)

<p align="center"><img src="https://i.imgur.com/gUAmqcR.png" alt=""></p>

### Меню спавна

Мод рассчитан на одиночную Just Cause 3 в Steam, Build ID 20206564. Чтобы установить мод вручную, закройте игру, сохраните копию текущей `xinput9_1_0.dll`, если она есть, и поместите собранную DLL рядом с `JustCause3.exe`.

Параметр запуска Steam `-quickstart` по-прежнему позволяет пропустить вступление.

- В загруженном мире наведите прицел на свободное место и нажмите **F1**. Поле поиска сразу принимает ввод.
- Выберите категорию мышью или клавишами **← / →**. Поиск фильтрует текущую категорию по названию и внутреннему ID без учёта регистра. Поддерживается вставка через **Ctrl+V**.
- Листайте результаты колесом мыши или клавишами **PgUp / PgDn**. Выберите строку мышью или клавишами **↑ / ↓** и нажмите **Enter** или **«Заспавнить»**. Без выбранной строки Enter пропускается. Сущность создаётся в точке прицеливания оригинальной команды `spawn`.
- **F1** или **Esc** закрывает меню. Клавиша **~** открывает исходную консоль.

В каталоге 154 позиции базовой игры в семи вкладках. **Машины** включают мотоциклы, грузовики и бронетехнику. Также доступны **Авиация**, **Лодки**, **NPC**, **Оружие**, **Животные** и **Объекты**. В главном меню, во время загрузки и на паузе спавн заблокирован. Для проверки лодок наведите прицел на воду.

Чтобы создать вооружённых NPC, выберите во вкладке **NPC** одну из стычек, например **«Вооружённая стычка у дороги»**. Штатный сценарий игры создаёт группу бойцов с их снаряжением. У одиночных NPC сохраняется поведение стандартной команды спавна. [Обсуждение в исходном моде](https://github.com/aaronkirkham/jc3-console-thingy/issues/11)

### Commands
 - `spawn` - Spawn everything! Vehicles, characters, animals & props.
 - `event` - Trigger game events - **CAUTION** - Stick to using only the hints, unless you know what the event does
 - `world` - Change world parameters

### Controls
 - `Tilde` (`~`) - Toggle the console input box
 - `Escape` - Clear current input text
 - `Up/Down Arrows` - Navigate the input history
 - `TAB` - Change focus to the hints list
 - **When hints list is focused**
   - `Escape` - Return focus to main input
   - `Up/Down Arrows` - Navigate the list
   - `Enter` - Append the current hint to the input text

#### Building
If you want to compile the code yourself, you will need **Visual Studio 2017 or later** (or a compiler which supports C++17 nested namespaces)
 - Clone this repository
 - Run `configure.ps1` with PowerShell
 - Build `out/jc3-console-thing.sln` in Visual Studio using **Release | x64**. If the generated v141 toolset is unavailable, retarget to the installed toolset.
 - The build writes `out/Release/xinput9_1_0.dll`.
