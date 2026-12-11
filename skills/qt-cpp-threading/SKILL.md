---
name: qt-cpp-threading
description: Reviews and fixes Qt C++ code for thread-affinity bugs and UI-thread blocking - QObject ownership across threads, moveToThread patterns, signal/slot connection types, cross-thread calls, timers in worker threads, blocking calls on the GUI thread, and costly implicit-sharing detaches. Use when a Qt widgets or Qt Quick app freezes, stutters, prints "QObject: Cannot create children for a parent that is in a different thread" or "timers cannot be started from another thread", crashes in slots, or when the user asks how to move work off the Qt GUI thread.
license: MIT
metadata:
  author: perevozchiko
  version: "0.1"
---

# Qt threading and GUI responsiveness

Complements the official Qt agent skills (QML review, QML profiler): this
skill is about C++ threads, `QObject` affinity and keeping the event loop free.

## Rules to check the code against

1. **Every QObject lives in one thread** (`thread()`), the one that created it
   or the one it was moved to. Its slots invoked through queued connections,
   its timers and its events run in that thread. Child objects must live in the
   same thread as the parent.
2. **Widgets and most GUI classes (QWidget, QPixmap, QQuickItem) may only be
   used from the GUI thread.** Workers send results to the GUI via signals
   (queued connection) or `QMetaObject::invokeMethod(obj, lambda,
   Qt::QueuedConnection)`.
3. **Subclassing QThread and adding slots to it is a trap**: the QThread
   object itself lives in the creating thread, so its slots run there. Prefer
   the worker-object pattern:
   ```cpp
   auto* thread = new QThread(this);
   auto* worker = new Worker;            // no parent
   worker->moveToThread(thread);
   connect(thread, &QThread::finished, worker, &QObject::deleteLater);
   connect(thread, &QThread::finished, thread, &QObject::deleteLater);
   connect(this, &Controller::start, worker, &Worker::process);
   connect(worker, &Worker::done, this, &Controller::onDone);  // queued automatically
   thread->start();
   // shutdown: thread->quit(); thread->wait();
   ```
   Or use `QtConcurrent::run` + `QFutureWatcher`/`QFuture::then` for one-off
   tasks, or `QThreadPool` with `QRunnable` for many small ones.
4. **Connection types**: `Qt::AutoConnection` decides at emit time by
   comparing the receiver's thread with the emitting thread.
   `Qt::DirectConnection` across threads runs the slot in the emitter's thread
   (race). `Qt::BlockingQueuedConnection` to the same thread deadlocks.
   Arguments of queued connections are copied; custom types need
   `Q_DECLARE_METATYPE` / `qRegisterMetaType` (Qt 5) and should be cheap to
   copy (implicitly shared or small).
5. **Timers and sockets** must be created and used in the thread where they
   live; create them inside the worker's slot that runs after `moveToThread`,
   not in the worker's constructor if the constructor ran in another thread,
   or give them the worker as parent before moving.
6. **No event loop, no queued delivery**: a thread whose overridden `run()`
   never calls `exec()` cannot run queued slots, timers or socket
   notifications for objects living in it.
7. **Deleting across threads**: use `deleteLater()` from the object's own
   thread or after its thread finished; never `delete` a QObject that may
   have pending queued events in another thread.

## GUI-thread blocking checklist

- File, network (synchronous `QNetworkReply` waits, `waitForReadyRead`),
  database or image decoding work in slots connected to UI signals.
- `QThread::wait()`, `QFuture::waitForFinished()`, `QEventLoop::exec()`
  nested loops, `processEvents()` used as a workaround (re-entrancy bugs).
- Model updates: for incremental changes use batched
  `beginInsertRows`/`endInsertRows` and ranged `dataChanged` instead of one
  signal per cell; for replacing all data a single `beginResetModel` is
  usually cheaper.
- Implicit sharing detaches: non-const access (`operator[]`, `begin()`) on
  a shared `QString`/`QList`/`QVector`/`QImage` copies the whole buffer;
  use `std::as_const`/`qAsConst`, `constBegin`, and `at()` in loops.
- Painting: expensive work in `paintEvent`; cache to `QPixmap`/`QImage` in
  the background and only blit on the GUI thread.

## Lifetime checks

- Leaked `QThread` objects (no `deleteLater` wiring), and
  "QThread: Destroyed while thread is still running" when a running thread's
  owner is destroyed: stop with `quit()` + `wait()` in the owner's destructor.

## How to verify

- Measure: `QElapsedTimer` around slots, or the event-loop watchdog pattern
  (a 50 ms `QTimer` that logs when it fires late) to catch blocking calls.
- Run under TSan (`-fsanitize=thread`) with a Qt build that has TSan support
  for real races; Qt's own warnings about cross-thread use are reliable
  hints, so treat them as errors (`QT_FATAL_WARNINGS=1` in tests).

If Qt is not installed, review by reading, mark findings as unverified,
and name the runtime warnings Qt would print for each.

## Report

Order findings by severity (crash or race, freeze, deadlock, warning):

```
1. [crash|freeze|deadlock|warning] <object> lives in <thread>, touched from <thread>  (file:line)
   Consequence: <...>
   Fix: <move creation / connection type / worker object>
```
Then show the fixed signal/slot wiring explicitly.
