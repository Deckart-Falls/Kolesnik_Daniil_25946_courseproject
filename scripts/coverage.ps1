# Из корня проекта этот скрипт собирает инструментированную версию, запускает тесты и создаёт отчёты.
# Первый запуск с -InstallTools устанавливает gcovr в локальное виртуальное окружение.
param(
    # Корневая папка комплекта Qt, содержащего bin и lib.
    [string]$QtPrefix = 'C:\Qt\6.12.0\mingw_64',
    # GCC и gcov должны относиться к одному и тому же комплекту компилятора.
    [string]$ToolchainBin = 'C:\Qt\Tools\mingw1510_64\bin',
    # Путь к CMake, который настраивает и собирает проект.
    [string]$CMake = 'C:\Qt\Tools\CMake_64\bin\cmake.exe',
    # Ninja выполняет команды сборки, подготовленные CMake.
    [string]$Ninja = 'C:\Qt\Tools\Ninja\ninja.exe',
    # Python используется для создания изолированного окружения при первом запуске.
    [string]$Python = 'python',
    # Число параллельных задач сборки и обработки покрытия.
    [int]$Jobs = 4,
    # Явно разрешает создать окружение и установить закреплённые инструменты отчётов.
    [switch]$InstallTools
)

# Прерываем выполнение при ошибках PowerShell и обнаруживаем опечатки в переменных.
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
# Пути вычисляются от расположения скрипта, поэтому запуск возможен из другой рабочей папки.
$repoRoot = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$buildPath = Join-Path $repoRoot 'build\coverage'
$reportPath = Join-Path $repoRoot 'docs\testing'
$reportData = Join-Path $buildPath 'report-data'
$venvPath = Join-Path $repoRoot 'build\coverage-tools'
$reportPython = Join-Path $venvPath 'Scripts\python.exe'
$gcov = Join-Path $ToolchainBin 'gcov.exe'
$compiler = Join-Path $ToolchainBin 'g++.exe'

# Внешняя программа не всегда вызывает исключение PowerShell: отдельно проверяем её код возврата.
function Invoke-Checked {
    param([string]$Executable, [string[]]$Arguments)
    & $Executable @Arguments
    if ($LASTEXITCODE -ne 0) { throw "Command failed ($LASTEXITCODE): $Executable $($Arguments -join ' ')" }
}

# Сохраняем окружение вызывающего сеанса и восстанавливаем его в finally.
$previousPath = $env:PATH
$previousPythonPath = $env:PYTHONPATH
Push-Location -LiteralPath $repoRoot
try {
    if ($Jobs -lt 1) { throw 'Jobs must be positive' }
    foreach ($path in @($QtPrefix, $gcov, $compiler, $CMake, $Ninja)) {
        if (-not (Test-Path -LiteralPath $path)) { throw "Required tool/path not found: $path" }
    }
    # Изолируем Python-пакеты gcovr от постороннего PYTHONPATH текущего сеанса.
    $env:PYTHONPATH = ''
    $env:PATH = $ToolchainBin + ';' + (Join-Path $QtPrefix 'bin') + ';' + $previousPath
    # Зависимости отчёта устанавливаются только локально в build/coverage-tools.
    if ($InstallTools) {
        if (-not (Test-Path -LiteralPath $reportPython)) {
            Invoke-Checked $Python @('-m', 'venv', $venvPath)
        }
        Invoke-Checked $reportPython @('-m', 'pip', 'install', '-r', (Join-Path $repoRoot 'requirements-coverage.txt'))
    }
    if (-not (Test-Path -LiteralPath $reportPython)) { throw 'Run this script with -InstallTools on first use' }
    # До измерения проверяем закреплённую версию gcovr и совместимость gcov с GCC.
    $gcovrVersion = (& $reportPython -c 'import importlib.metadata; print(importlib.metadata.version("gcovr"))').Trim()
    if ($LASTEXITCODE -ne 0 -or $gcovrVersion -ne '8.4') { throw 'Expected gcovr 8.4; rerun with -InstallTools' }
    $compilerVersion = (& $compiler -dumpfullversion).Trim()
    $gcovVersion = ((& $gcov --version) | Select-Object -First 1)
    if ($LASTEXITCODE -ne 0 -or $gcovVersion -notmatch [regex]::Escape($compilerVersion)) { throw 'GCC and gcov versions must match' }

    New-Item -ItemType Directory -Path $buildPath -Force | Out-Null
    New-Item -ItemType Directory -Path $reportPath -Force | Out-Null
    New-Item -ItemType Directory -Path $reportData -Force | Out-Null
    # До сборки помечаем замер незавершённым, чтобы старый успешный статус не подтверждал новый сбойный запуск.
    '<coverage-run status="in-progress" />' | Set-Content -LiteralPath (Join-Path $reportPath 'run.xml') -Encoding UTF8
    # Всегда используем отдельную Debug-сборку с флагами покрытия, не смешивая её с обычной сборкой.
    Invoke-Checked $CMake @('-S', $repoRoot, '-B', $buildPath, '-G', 'Ninja',
        '-DCMAKE_BUILD_TYPE=Debug', '-DBUILD_TESTING=ON', '-DCAFE_ENABLE_COVERAGE=ON',
        "-DCMAKE_PREFIX_PATH=$QtPrefix", "-DCMAKE_CXX_COMPILER=$compiler", "-DCMAKE_MAKE_PROGRAM=$Ninja")
    Invoke-Checked $CMake @('--build', $buildPath, '--parallel', "$Jobs")

    # Удаляем только счётчики прошлого запуска внутри проверенной отдельной папки build/coverage.
    $resolvedBuild = (Resolve-Path -LiteralPath $buildPath).Path
    if ($resolvedBuild -ne [IO.Path]::GetFullPath((Join-Path $repoRoot 'build\coverage'))) { throw 'Unexpected coverage build path' }
    Get-ChildItem -LiteralPath $resolvedBuild -Recurse -Filter '*.gcda' -File | ForEach-Object {
        if (-not $_.FullName.StartsWith($resolvedBuild + [IO.Path]::DirectorySeparatorChar, [StringComparison]::OrdinalIgnoreCase)) {
            throw 'Coverage counter resolved outside build/coverage'
        }
        Remove-Item -LiteralPath $_.FullName -Force
    }
    # Запускаем все обнаруженные сценарии GoogleTest и сохраняем результаты выполнения в JUnit XML.
    $ctest = Join-Path (Split-Path -Parent $CMake) 'ctest.exe'
    Invoke-Checked $ctest @('--test-dir', $buildPath, '--output-on-failure', '--output-junit', (Join-Path $reportPath 'tests.xml'))

    # gcovr разбирает путь как команду оболочки: нужны прямые слеши и кавычки вокруг пути.
    $gcovCommand = '"' + $gcov.Replace('\', '/') + '"'
    # Исходники проекта имеют UTF-8: явная кодировка нужна для читаемой кириллицы в HTML.
    $baseArguments = @('-m', 'gcovr', '--root', $repoRoot, '--gcov-executable', $gcovCommand,
        '--source-encoding', 'utf-8', '--no-markers', '-j', "$Jobs")
    # Основная методика убирает технические переходы исключений и недостижимые ветви компилятора.
    # Прикладные условия остаются проверяемыми, а комментарии исключения покрытия запрещены флагом --no-markers.
    $policy = @('--exclude-throw-branches', '--exclude-unreachable-branches')
    # Обязательная область - все .cpp ядра. Из одного замера создаём XML, автономный HTML и служебный JSON.
    $coreArguments = $baseArguments + @('--filter', 'src/core/.*\.cpp$') + $policy + @(
        '--cobertura', (Join-Path $reportPath 'coverage.xml'), '--cobertura-pretty',
        '--html-details', (Join-Path $reportPath 'coverage.html'),
        '--html-single-page', 'js-enabled', '--html-self-contained',
        '--html-title', 'CafeOrders: src/core C++ - filtered branches',
        '--json', (Join-Path $reportData 'coverage.json'),
        '--json-summary', (Join-Path $reportData 'summary.json'), '--json-summary-pretty',
        '--print-summary', '--fail-under-line', '100', '--fail-under-branch', '100', $buildPath)
    & $reportPython @coreArguments
    # Сохраняем код порога, но сначала формируем дополнительные отчёты и сведения о запуске.
    $coverageExit = $LASTEXITCODE

    # Дополнительно сохраняем все технические ветви GCC для сравнения с основной методикой.
    Invoke-Checked $reportPython ($baseArguments + @('--filter', 'src/core/.*\.cpp$',
        '--cobertura', (Join-Path $reportPath 'raw-core.xml'), '--cobertura-pretty',
        '--html-details', (Join-Path $reportPath 'raw-core.html'),
        '--html-single-page', 'js-enabled', '--html-self-contained',
        '--html-title', 'CafeOrders: src/core C++ - all GCC branches',
        '--json-summary', (Join-Path $reportData 'raw-core-summary.json'), '--json-summary-pretty', $buildPath))
    # SQLite измеряется отдельно и не подмешивается к обязательному показателю ядра.
    Invoke-Checked $reportPython ($baseArguments + @('--filter', 'src/storage/.*\.cpp$') + $policy + @(
        '--cobertura', (Join-Path $reportPath 'storage.xml'), '--cobertura-pretty',
        '--html-details', (Join-Path $reportPath 'storage.html'),
        '--html-single-page', 'js-enabled', '--html-self-contained',
        '--html-title', 'CafeOrders: SQLite storage C++ - filtered branches',
        '--json-summary', (Join-Path $reportData 'storage-summary.json'), '--json-summary-pretty', $buildPath))

    $summary = Get-Content -LiteralPath (Join-Path $reportData 'summary.json') -Raw | ConvertFrom-Json
    # Сверяем список файлов: новый .cpp с нулевым покрытием тоже обязан попасть в отчёт.
    $expectedFiles = @(Get-ChildItem -LiteralPath (Join-Path $repoRoot 'src\core') -Recurse -Filter '*.cpp' -File |
        ForEach-Object { $_.FullName.Substring($repoRoot.Length + 1).Replace('\', '/') } | Sort-Object)
    $reportedFiles = @($summary.files | ForEach-Object { $_.filename } | Sort-Object)
    if (Compare-Object $expectedFiles $reportedFiles) { throw 'The core report must contain every src/core/*.cpp file' }

    # Хеши кода, тестов, схемы и настроек связывают отчёты с конкретным содержимым рабочей копии.
    $inputFiles = @('CMakeLists.txt', 'requirements-coverage.txt', 'scripts/coverage.ps1')
    foreach ($directory in @('src', 'tests', 'data')) {
        $inputFiles += Get-ChildItem -LiteralPath (Join-Path $repoRoot $directory) -Recurse -File |
            Where-Object { $_.Extension -in @('.h', '.cpp', '.sql', '.qrc') } |
            ForEach-Object { $_.FullName.Substring($repoRoot.Length + 1).Replace('\', '/') }
    }
    $manifest = @($inputFiles | Sort-Object | ForEach-Object {
        [ordered]@{ path = $_; sha256 = (Get-FileHash -LiteralPath (Join-Path $repoRoot $_) -Algorithm SHA256).Hash.ToLowerInvariant() }
    })
    $gitHead = (& git -c "safe.directory=$repoRoot" rev-parse HEAD 2>$null)
    if ($LASTEXITCODE -ne 0) { $gitHead = 'unavailable' }
    $gitStatus = @(& git -c "safe.directory=$repoRoot" status --porcelain 2>$null)
    # Записываем версии инструментов, состояние Git и методику для воспроизводимости измерения.
    $metadata = [ordered]@{
        measured_at_utc = [DateTime]::UtcNow.ToString('o')
        compiler = $compilerVersion; gcov = $gcovVersion; gcovr = $gcovrVersion
        googletest = '1.18.0'; test_runner = 'CTest with individual GoogleTest discovery'
        python = (& $reportPython --version); cmake = ((& $CMake --version) | Select-Object -First 1)
        git_head = $gitHead; working_tree_changes = $gitStatus
        build = 'build/coverage'; build_type = 'Debug'
        compile_options = @('--coverage', '-O0', '-g', '-fprofile-abs-path')
        core_scope = 'all src/core/*.cpp; headers, UI, tests, Qt and generated code outside this metric'
        branch_policy = @('exclude-throw-branches', 'exclude-unreachable-branches', 'no-markers')
        raw_compiler_comparison = 'raw-core.xml'; storage_measured_separately = 'storage.xml'
        html_reports = @('coverage.html', 'raw-core.html', 'storage.html')
        coverage_gate_exit_code = $coverageExit
    }
    # XmlWriter корректно экранирует имена и значения и сохраняет метаданные в UTF-8.
    $xmlSettings = New-Object System.Xml.XmlWriterSettings
    $xmlSettings.Indent = $true
    $xmlSettings.Encoding = New-Object System.Text.UTF8Encoding($false)
    $writer = [System.Xml.XmlWriter]::Create((Join-Path $reportPath 'run.xml'), $xmlSettings)
    try {
        $writer.WriteStartDocument()
        $writer.WriteStartElement('coverage-run')
        $runStatus = 'failed'
        if ($coverageExit -eq 0) { $runStatus = 'passed' }
        $writer.WriteAttributeString('status', $runStatus)
        foreach ($key in $metadata.Keys) {
            $writer.WriteStartElement($key)
            foreach ($value in @($metadata[$key])) { $writer.WriteElementString('value', [string]$value) }
            $writer.WriteEndElement()
        }
        $writer.WriteStartElement('sources')
        foreach ($entry in $manifest) {
            $writer.WriteStartElement('file')
            $writer.WriteAttributeString('path', $entry.path)
            $writer.WriteAttributeString('sha256', $entry.sha256)
            $writer.WriteEndElement()
        }
        $writer.WriteEndElement()
        $writer.WriteStartElement('python-packages')
        foreach ($package in @(& $reportPython -m pip freeze)) { $writer.WriteElementString('package', $package) }
        $writer.WriteEndElement()
        $writer.WriteEndElement()
        $writer.WriteEndDocument()
    } finally { $writer.Dispose() }
    # Порог проверяется после записи результатов: неуспешный замер остаётся доступен для анализа.
    if ($coverageExit -ne 0) { throw "Core coverage gate failed ($coverageExit). Reports were saved in docs/testing" }
    Write-Output "Coverage gate passed. XML: $(Join-Path $reportPath 'coverage.xml')"
    Write-Output "HTML: $(Join-Path $reportPath 'coverage.html')"
} finally {
    # Восстанавливаем переменные окружения и рабочую папку даже после исключения.
    $env:PATH = $previousPath
    $env:PYTHONPATH = $previousPythonPath
    Pop-Location
}
