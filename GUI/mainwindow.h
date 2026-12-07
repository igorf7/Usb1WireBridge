#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "usertypes.h"
#include "customhid.h"
#include "onewire.h"
#include <QMainWindow>
#include <QLayout>
#include <QLabel>
#include <QSpinBox>
#include <QCheckBox>
#include <QMap>
#include <QElapsedTimer>

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

protected:
    int usbPollingEvent = 0;
    int owPollingEvent = 0;
    void timerEvent(QTimerEvent *event);

public slots:
    void onShowStatusBar(const QString &str, int timeout);
    void onUsbConnected();
    void onUsbDisconnected();

private slots:
    void onStart();
    void onConnectButtonClicked();
    void onSearchButtonClicked();
    void onStartButtonClicked();
    void onDeviceComboBoxChanged(int index);
    void onClearButtonClicked();
    void onInfoButtonClicked();

private:
    Ui::MainWindow *ui;

    /* Report ID (1 byte) + report data (63 bytes, RPT3_COUNT = 0x3F) */
    static const size_t USB_BUFF_SIZE = 64;
    static const int USB_POLLING_PERIOD = 10;
    /* Firmware sends a heartbeat every 300 ms; allow five missed packets */
    static const int HEARTBEAT_TIMEOUT_MS = 1500;

    CustomHid *hidDevice = nullptr;
    QElapsedTimer heartbeatTimer;
    QList<quint64> owDeviceAddressList;
    QHash<quint64, int> selDevices;

    int owPollingTime = 1000; // ms
    int owTotalDeviceCount = 0;
    int owSelDeviceCount = 0;
    int owDevIndex = 0;

    quint32 rxCounter = 0;

    bool isConnected = false;
    bool isUsbPollRunning = false;
    bool isOwSearchDone = false;
    bool isOwPollRunning = false;

    quint8 rxUsbBuffer[USB_BUFF_SIZE];
    quint8 txUsbBuffer[USB_BUFF_SIZE];

    void startPolling();
    void owDataRead(quint16 read_data_len);
    void usbSend(TOpcode opcode, const QByteArray &tx_data);
    void handleReceivedPacket(int len);
    void initDeviceComboBox();
};
#endif // MAINWINDOW_H
