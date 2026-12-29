#pragma once

class QNetworkAccessManager;
class QWidget;

void installDevLog();                          // keeps recent log messages
void watchNetwork(QNetworkAccessManager *nam); // keeps recent requests
void showDevMenu(QWidget *parent, QNetworkAccessManager *nam);
