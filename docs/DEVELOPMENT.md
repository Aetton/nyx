# Сборка и проверка Blackwall

## Окружение

Windows 11 x64, Visual Studio 2022 с компонентами C++ Desktop и Windows SDK, CMake 3.21+, Qt Widgets 6.5+ под MSVC x64. В [Blackwall CI](../.github/workflows/blackwall.yml) используются windows-2022 и Qt 6.8.3 win64_msvc2022_64. Rust для панели не нужен.

Открой Developer PowerShell в корне репозитория. Добавь каталог bin установленного Qt в PATH. Если CMake не находит Qt, передай CMAKE_PREFIX_PATH с путём к каталогу комплекта Qt, содержащему bin и lib.

```powershell
Get-Command cmake, windeployqt
cmake -S shell -B build -G "Visual Studio 17 2022" -A x64
if ($LASTEXITCODE) { throw "CMake configure failed" }
cmake --build build --config Release
if ($LASTEXITCODE) { throw "Build failed" }
$dest = Join-Path $env:TEMP ("nyx-" + [guid]::NewGuid().ToString())
New-Item -ItemType Directory -Path $dest | Out-Null
Copy-Item .\build\Release\nyx-panel.exe $dest
$exe = Join-Path $dest 'nyx-panel.exe'
windeployqt --release --no-translations $exe
if ($LASTEXITCODE) { throw "Qt deployment failed" }
$oldPath = $env:PATH
try {
    $env:PATH = "$env:SystemRoot\system32;$env:SystemRoot"
    $process = Start-Process -FilePath $exe -ArgumentList '--smoke' -PassThru
    if (!$process.WaitForExit(15000) -or $process.ExitCode -ne 0) {
        throw "Panel smoke test failed"
    }
} finally {
    $env:PATH = $oldPath
}
Write-Output $dest
```

Для интерактивной проверки закрой запущенную копию через «Закрыть NYX» и выполни в той же консоли `Start-Process -FilePath $exe`. При передаче сборки сохраняй всю структуру каталога.

## Что проверяет автоматизация

Blackwall запускается на push и вручную. После сборки и windeployqt раннер запускает --smoke с сокращённым PATH. Проверяются создание окна, непустой снимок, часы, значок, фильтрация списка, обратный порядок виджетов и возврат к стандартному при неверном списке. Тест не регистрирует AppBar и не оценивает внешний вид. Отдельный [workflow Windows](../.github/workflows/windows.yml) собирает [тайлер](TILER.md).

## Ручная приёмка

Запиши SHA, версию Windows, масштаб и геометрию каждого экрана. Для сравнения удобно пройти сценарий дважды — на чистом профиле и с сохранённой перестановкой виджетов.

| Действие | Ожидаемый результат |
| --- | --- |
| Запустить панель и развернуть Блокнот | Заголовок остаётся доступен, панель задач Windows на месте |
| Запустить вторую копию | Второй AppBar не появляется |
| Проверить 34 и 56, затем вернуть исходную высоту | Рабочая область обновляется без двойного отступа |
| Открыть NYX, ввести часть имени, проверить Enter и пустую выдачу | Открывается выбранное приложение, пустой поиск без результатов ничего не запускает |
| Перенести часы влево, скрыть RAM, отменить | Исходный вид полностью восстановлен |
| Повторить и сохранить, закрыть и открыть NYX | Порядок и видимость сохранились. Календарь доступен у левого края |
| Нажать RAM, звук и «Окна» | Открываются диспетчер задач, параметры звука и список окон |
| Проверить 100%, 125%, 150%, длинный список и прокрутку | Текст не обрезается, полоса прокрутки не наезжает на подписи |
| Открыть полноэкранное приложение и вернуться | Панель не перекрывает приложение и возвращается после выхода |
| Закрыть NYX через настройки | Блокнот снова занимает доступную область без оставшегося зазора |

## Если что-то пошло не так

- Нет запуска после распаковки — проверь соседние Qt DLL и platforms/qwindows.dll. Не копируй один exe из архива.
- Код 2 при обычном старте — проверь существующий процесс и блокировку QLockFile. Не удаляй блокировку работающего экземпляра.
- Съехали виджеты — попробуй «Редактировать панель…» → «Сбросить» → «Сохранить». Для диагностики прочитай параметры командой `Get-ItemProperty 'HKCU:\Software\NYX\Blackwall'`. Сброс редактора не меняет высоту.
- В отчёте об ошибке укажи шаги, ожидаемое и фактическое поведение, повторяемость и масштаб. Отметь, запущен ли одновременно тайлер.
