# Lock-Free MPMC Job System

Проект на C++20. Есть очередь задач, в которую один или несколько потоков кладут
работу, а несколько рабочих потоков забирают её и выполняют.

## Основное

- `BoundedMpmcQueue` — lock-free очередь.
- `ThreadPool` — набор заранее созданных рабочих потоков.
- Пример с картинкой — изображение разбивается на части и размывается параллельно.
- Benchmark для сравнения lock-free очереди с очередью на `std::mutex`.


## Как работает пример с картинкой

Если запустить программу без аргументов:

```bash
./build/image_processor
```

она сама создаёт тестовый градиент 1280x720, размывает его и сохраняет результат
в файл:

```text
blurred.ppm
```

Если передать своё изображение в формате PPM:

```bash
./build/image_processor input.ppm output.ppm
```

тогда программа загрузит `input.ppm`, размоет его и сохранит результат в
`output.ppm`.

## Сколько потоков используется

По умолчанию `ThreadPool` создаёт столько рабочих потоков, сколько логических
ядер видит система:

```cpp
lockfree::ThreadPool<> pool;
```

На машине с 12 логическими ядрами будет создано 12 worker threads.

Можно задать число потоков вручную:

```cpp
lockfree::ThreadPool<> pool(4);
```

## Сборка

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```


## Запуск примера

```bash
./build/image_processor
```

или:

```bash
./build/image_processor input.ppm output.ppm
```
