#pragma once
#include "QtCompat.h"
#include <QString>
#include <string>

class QCoreApplication;
void installChinese(QCoreApplication& app);
QString translatedError(const std::string& error);
