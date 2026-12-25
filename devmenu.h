#pragma once

class QAbstractNetworkCache;
class QWidget;

void installDevLog();   // keeps recent log messages for the dev menu
void showDevMenu(QWidget *parent, QAbstractNetworkCache *cache);
