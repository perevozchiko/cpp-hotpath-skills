// Planted Qt threading bugs for qt-cpp-threading (review only; needs Qt 6 to build).
#include <QFile>
#include <QLabel>
#include <QThread>
#include <QTimer>

class Loader : public QThread {
  Q_OBJECT
 public:
  explicit Loader(QLabel* label) : label_(label) {
    timer_ = new QTimer(this);                       // created in GUI thread
    connect(timer_, &QTimer::timeout, this, &Loader::tick);
  }
 public slots:
  void tick() { label_->setText("tick"); }          // which thread runs this?
 protected:
  void run() override {
    timer_->start(100);                              // started from the worker thread
    QFile f("big.dat");
    f.open(QIODevice::ReadOnly);
    QByteArray data = f.readAll();
    label_->setText(QString::number(data.size()));  // GUI widget touched from worker
  }
 private:
  QLabel* label_;
  QTimer* timer_;
};

void onButton(QLabel* label) {
  auto* l = new Loader(label);
  l->start();
  l->wait();                                         // blocks GUI thread until load finishes
}
