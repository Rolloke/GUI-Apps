#include "helper.h"
#include "logger.h"
#include "actions.h"

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#include <QRegularExpression>
#else
#include <QRegExp>
#endif

#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
#include <QRandomGenerator>
#endif

#include <QStringList>
#include <QFile>
#include <QDir>
#include <QMessageBox>
#include <QInputDialog>
#include <QAction>
#include <QEvent>
#include <QWhatsThisClickedEvent>
#include <QThread>
#include <QSpacerItem>
#include <QGridLayout>
#include <QGuiApplication>
#include <QWindow>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QLabel>
#include <QCheckBox>

#ifdef USE_BOOST
#include <boost/algorithm/string.hpp>
#else
/// what
#include <cstring>
//#include <algorithm>
#endif

#include <map>

#ifdef _WIN32
  #include <windows.h>
  #include <processthreadsapi.h>
  #include <stdlib.h>
#else
  #include <fstream>
  #include <sstream>
#endif


namespace txt
{
   const char git[]             = "git";
   const char New[]             = "new";
   const char invalid[]         = "invalid";

   const char set_currentpath[] = "{cd}";
   const char cmd_recursive[]   = "{rec}";
   const char root_path[]       = "{root}";
   const char relative_path[]   = "{rel_path}";
   const char file_name[]       = "{name}";
   const char file_ext[]        = "{extension}";
   const char file_basename[]   = "{basename}";

   const char no_double_entries[] = "no_double_entries";
}


QString getSettingsName(const QString& aItemName)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    static const QRegularExpression fRegEx("([A-Z][A-Za-z0-9:\\[]+)");
    auto match = fRegEx.match(aItemName);
    if (match.isValid())
    {
        const auto captured = match.capturedTexts();
#else
    static const QRegExp fRegEx("([A-Z][A-Za-z0-9:\\[]+)");
    int fPos = fRegEx.indexIn(aItemName);
    if (fPos != -1 && fRegEx.captureCount())
    {
        const auto captured = fRegEx.capturedTexts();
#endif
        QString fTemp = captured[0];
        fTemp = fTemp.replace(":", "_");
        fTemp = fTemp.replace("[", "_");
        return fTemp;
    }
    else return aItemName;
}

/**
 * @brief Formatiert eine Dateigröße in eine menschenlesbare Zeichenkette.
 *
 * Die Funktion konvertiert eine Dateigröße in Byte in die jeweils größte
 * passende Binäreinheit (KB, MB, GB oder TB). Die Umrechnung erfolgt auf
 * Basis von Zweierpotenzen (1 KB = 1024 Byte, 1 MB = 1024 KB usw.).
 *
 * Der Nachkommaanteil wird aus den nächstkleineren 1024er-Schritten gebildet
 * und besteht immer aus drei Ziffern. Beispielsweise wird eine Größe von
 * 1536 Byte als "1.500 KB" dargestellt.
 *
 * Größen kleiner als 1024 Byte werden unverändert in Byte ausgegeben.
 *
 * @param aSize Dateigröße in Byte.
 *
 * @return Eine formatierte Zeichenkette mit der Größe und der passenden
 *         Einheit (B, KB, MB, GB oder TB).
 *
 * @note Die Funktion verwendet Binärpräfixe (1024er-Schritte), gibt jedoch
 *       die Einheiten "KB", "MB", "GB" und "TB" anstelle der normgerechten
 *       Bezeichnungen "KiB", "MiB", "GiB" und "TiB" aus.
 */
QString formatFileSize(quint64 aSize)
{
    using namespace std;

    static map<quint64, QString> exponents;
    const quint64 tera_exponent = 40;
    const quint64 giga_exponent = 30;
    const quint64 mega_exponent = 20;
    const quint64 kilo_exponent = 10;
    const quint64 one = 1;
    const qint32 thousand_digit = 3;
    if (exponents.empty())
    {
        exponents[one << tera_exponent] = "TB";
        exponents[one << giga_exponent] = "GB";
        exponents[one << mega_exponent] = "MB";
        exponents[one << kilo_exponent] = "KB";
    }

    quint64 exponent = tera_exponent;
    for (auto fIt = exponents.rbegin(); fIt != exponents.rend(); ++fIt)
    {
        if (aSize > fIt->first)
        {
            QString thousands = QString::number(static_cast<quint64>((aSize & (fIt->first-1))) >> (exponent - kilo_exponent));
            while (thousands.size() < thousand_digit) thousands = "0" + thousands;
            QString number = QString::number(static_cast<quint64>(aSize >> exponent)) + "."
                      + thousands + " " + fIt->second;
            return number;
        }
        exponent -= kilo_exponent;
    }
    return QString::number(aSize) + " B";
}

QString formatPermissions(const QFile::Permissions& permissions)
{
    QString text = "Owner: ";
    if (permissions.testFlag(QFileDevice::ReadOwner))  text += "R";
    if (permissions.testFlag(QFileDevice::WriteOwner)) text += "W";
    if (permissions.testFlag(QFileDevice::ExeOwner))   text += "X";
    text += ", User: ";
    if (permissions.testFlag(QFileDevice::ReadUser))   text += "R";
    if (permissions.testFlag(QFileDevice::WriteUser))  text += "W";
    if (permissions.testFlag(QFileDevice::ExeUser))    text += "X";
    text += ", Group: ";
    if (permissions.testFlag(QFileDevice::ReadGroup))  text += "R";
    if (permissions.testFlag(QFileDevice::WriteGroup)) text += "W";
    if (permissions.testFlag(QFileDevice::ExeGroup))   text += "X";
    text += ", Other: ";
    if (permissions.testFlag(QFileDevice::ReadOther))  text += "R";
    if (permissions.testFlag(QFileDevice::WriteOther)) text += "W";
    if (permissions.testFlag(QFileDevice::ExeOther))   text += "X";

    return text;
}

QString get_word_at_position(const QString& sentence, int pos)
{
    for (; pos > 0; --pos)
    {
        if (sentence[pos] == ' ')
        {
            ++pos;
            break;
        }
    }
    int end = sentence.indexOf(' ', pos);
    if (end == -1) end = sentence.size();
    if (pos >= 0 && (end - pos) > 1)
    {
        return sentence.mid(pos, end-pos);
    }
    return sentence;
}

bool is_whole_word(const QString& text)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    static const QRegularExpression fRegEx("([A-Za-z][A-Za-z0-9_]+)");
    auto match = fRegEx.match(text);
    if (match.isValid())
    {
        const auto captured = match.capturedTexts();
        return  (captured.size() && text == captured[0]);
    }
#else
    static const QRegExp regex("([A-Za-z][A-Za-z0-9_]+)");
    if (regex.indexIn(text) != -1)
    {
        const auto captured = regex.capturedTexts();
        return  (captured.size() && text == captured[0]);
    }
#endif
    return false;
}
bool get_pid_list(const QString& name, QStringList& pid_list, QStringList& name_list)
{
    QString     pids;
    QStringList parts        = name.split("/");
    QString     process_name = parts.last();
#ifdef __linux__
    if (execute(QObject::tr("pidof %1").arg(process_name), pids, true) == 0 && pids.size() > 1)
    {
        pid_list =  pids.split(" ");
        for (auto & pid : pid_list)
        {
            QString name;
            execute(QObject::tr("cat /proc/%1/status | head -n 1 | awk -F: '{print $NF}'").arg(pid), name);
            name = name.replace("\n", "");
            pid  = pid.replace("\n", "");
            name = name.replace("\t", "");
            if (name.size())
            {
                name_list.append(name);
            }
        }
    }
    else if (execute("ps -e | tail -n 50", pids, true) == 0 && pids.size() > 1)
    {
        QStringList lines = pids.split("\n");
        for (int i = lines.size() - 1; i>0; --i)
        {
            if (lines[i].contains(process_name))
            {
                QString line = lines[i].trimmed();
                line = line.split(" ")[0];
                pid_list.append(line);
                if (execute(QObject::tr("pgrep -P %1").arg(line), pids, true) == 0 && pids.size() > 1)
                {
                    pid_list.append(pids.split("\n"));
                    name_list.append(line);
                }
            }
        }
    }
#else
    if (execute("tasklist /APPS", pids, true) == 0 && pids.size() > 1)
    {
        QStringList lines = pids.split("\r\n");
        for (int i = lines.size() - 1; i > 2; --i)
        {
            if (lines[i].contains(process_name, Qt::CaseInsensitive))
            {
                static const QRegularExpression fRegEx(" ([0-9]{1,}) ");
                /// NOTE: output of tasklist
                /// QString str = "SearchHost.exe (CortanaUI)                             9624       142.456 K MicrosoftWindows.Client.CBS_1000.26100.84.0_x64__c";
                /// "([\w.]{1,} [\w\(\)\.]{1,}[ ]{1,})([\d]{1,9})[ ]{1,}([\d\.]{1,9})(.*)"
                /// "([^\d]{1,})([\d]{1,})[^\d]{1,}([\d\.]{1,}) (.*)"
                auto match = fRegEx.match(lines[i]);
                if (match.isValid())
                {
                    const auto captured = match.capturedTexts();
                    if (captured.count() == 2)
                    {
                        pid_list.append(captured[1]);
                        name_list.append(lines[i].left(lines[i].indexOf(" ")));
                    }
                }
            }
        }
    }
#endif
    return pid_list.size() > 0;
}

QString get_errno_text()
{
#ifdef __linux__
    return QString(strerror(errno));
#else
    char error_text[MAXERRORLENGTH];
    strerror_s(error_text, MAXERRORLENGTH, errno);
    return QString(error_text);
#endif
}

void deleteTopLevelItemOfSelectedTreeWidgetItem(QTreeWidget& aTree, const tGTLIFunction &function)
{
    const auto fList = aTree.selectedItems();
    for (const auto& fSelected : std::as_const(fList))
    {
        auto top_level_item = getTopLevelItem(aTree, fSelected);
        if (top_level_item)
        {
            if (callMessageBox(dynamic_cast<QWidget*>(aTree.parent()), QObject::tr("Delete %1 entry;%1"), QObject::tr("Tree"), top_level_item->text(0), to_one) & QMessageBox::Yes)
            {
                if (function)
                {
                    function(top_level_item);
                }
                aTree.removeItemWidget(top_level_item, 0);
                delete top_level_item;
            }
        }
    }
}

void deleteSelectedTreeWidgetItem(QTreeWidget& aTree)
{
    const auto fList = aTree.selectedItems();
    for (const auto& fSelected : std::as_const(fList))
    {
        auto fParent = fSelected->parent();
        if (fParent)
        {
            fParent->removeChild(fSelected);
            delete fSelected;
        }
        else if (callMessageBox(dynamic_cast<QWidget*>(aTree.parent()), QObject::tr("Delete %1 entry;%1"), QObject::tr("Tree"), fSelected->text(0), to_one) & QMessageBox::Yes)
        {
            aTree.removeItemWidget(fSelected, 0);
            delete fSelected;
        }
    }
}

void deleteAllTreeWidgetItem(QTreeWidget& aTree)
{
    for (int i=0; i<aTree.topLevelItemCount(); ++i)
    {
        aTree.takeTopLevelItem((i));
    }
}

int getItemLevel(QTreeWidgetItem* aItem)
{
    int fLevel = 1;
    while (aItem)
    {
        aItem = aItem->parent();
        --fLevel;
    }
    return -fLevel;
}

QTreeWidgetItem* getTopLevelItem(QTreeWidget& aTree, QTreeWidgetItem* aItem, const tGTLIFunction& function)
{
    while (aItem && aTree.indexOfTopLevelItem(aItem) == -1)
    {
        if (function)
        {
            function(aItem);
        }
        aItem = aItem->parent();
    }
    return aItem;
}

QTreeWidgetItem* find_root_and_partial_path(QTreeWidget& aTree, QString& repository_root, QString& file_path_part)
{
    for (int i=0; i<aTree.topLevelItemCount(); ++i)
    {
        const QString text = aTree.topLevelItem(i)->text(0);
        if (file_path_part.indexOf(text) == 0)
        {
            repository_root = text;
            file_path_part = file_path_part.right(file_path_part.size() - text.size() - 1);
            return aTree.topLevelItem(i);
        }
    }
    return nullptr;
}


/**
 * @brief Führt eine Funktion rekursiv für einen Baumknoten und dessen Kinder aus.
 *
 * Die Funktion durchläuft den Teilbaum beginnend bei @p aItem in Tiefensuche (Depth-First Traversal).
 * Für jeden besuchten Knoten wird die übergebene Callback-Funktion aufgerufen.
 *
 * Der Callback wird bei inneren Knoten zweimal ausgeführt:
 * - Vor der Verarbeitung der Kindknoten mit der aktuellen Verschachtelungstiefe.
 * - Nach der Verarbeitung aller Kindknoten mit dem Levelwert `-1`.
 *
 * Blattknoten werden nur berücksichtigt, wenn @p also_leaf den Wert
 * `true` besitzt. In diesem Fall erfolgt lediglich der Aufruf vor der
 * Verarbeitung (da keine Kindknoten vorhanden sind).
 *
 * @param aItem     Wurzel des zu durchlaufenden Teilbaums.
 * @param function  Callback-Funktion, die für die besuchten Knoten aufgerufen
 *                  wird. Der zweite Parameter enthält entweder die aktuelle
 *                  Verschachtelungstiefe oder den Wert `-1`, um das Ende der
 *                  Verarbeitung eines inneren Knotens zu kennzeichnen.
 * @param also_leaf Gibt an, ob Blattknoten ebenfalls verarbeitet werden sollen.
 *                  Ist der Wert `false`, werden ausschließlich innere Knoten
 *                  berücksichtigt.
 * @param level     Aktuelle Verschachtelungstiefe des Knotens. Der Startwert
 *                  beträgt üblicherweise `0` und wird bei jedem Rekursionsschritt
 *                  um eins erhöht.
 *
 * @note Der Callback kann den Wert `level == -1` verwenden, um Aktionen
 *       nach der vollständigen Verarbeitung aller Kindknoten eines Knotens
 *       auszuführen (Post-Order-Verarbeitung).
 */
void do_with_item_and_children(QTreeWidgetItem* aItem, const tGTLIFunction2 &function, bool also_leaf, int level)
{
    auto count = aItem->childCount();
    if (also_leaf || count)
    {
        function(aItem, level);
    }

    for (int i=0; i<count; ++i)
    {
        if (!also_leaf && aItem->child(i)->childCount() == 0)
        {
            continue;
        }

        do_with_item_and_children(aItem->child(i), function, also_leaf, level + 1);
    }

    if (count)
    {
        function(aItem, -1);
    }
}

void toggle_expand_item(QTreeWidgetItem* item)
{
    bool expand = !item->isExpanded();
    auto expand_item = [&](QTreeWidgetItem*the_item, int level)
    {
        if (level >= 0)
        {
            the_item->setExpanded(expand);
        }
    };
    do_with_item_and_children(item, expand_item, false);
    item->setExpanded(!expand);
}

void extract_text_of_tree(QTreeWidgetItem* item, QString& text, int column)
{
    auto extract_text_of_item = [&text, column](QTreeWidgetItem*the_item, int level)
    {
        if (level >= 0)
        {
            QString str(level * 2, ' ');
            text += str + "- ";
            const int columns = the_item->columnCount();
            if (column == -1)
            {
                text += "| ";
                for (int column=0; column < columns; ++column)
                {
                    text += the_item->text(column);
                    text += " | ";
                }
            }
            else if (column < columns)
            {
                text += the_item->text(column);
            }
            text += "\n";
        }
    };
    do_with_item_and_children(item, extract_text_of_item, true);
}

QTreeWidgetItem* find_child_item(QTreeWidgetItem*parent_item, int column, const QString& name)
{
    for (int i=0; i<parent_item->childCount(); ++i)
    {
        if (parent_item->child(i)->text(column) == name)
        {
            return parent_item->child(i);
        }
    }
    return nullptr;
}

bool containsPathAsChildren(QTreeWidgetItem*parent_item, int column, const QString& right_path)
{
    const QStringList right_parts = right_path.split('/');
    for (const auto&file_name : std::as_const(right_parts))
    {
        parent_item = find_child_item(parent_item, column, file_name);
        if (!parent_item)
        {
            break;
        }
    }
    return parent_item != nullptr;
}

QTreeWidgetItem* insert_as_tree(QTreeWidgetItem* parent_item, int column, const QStringList& path, int level)
{
    QTreeWidgetItem* new_child_item = find_child_item(parent_item, column, path[level]);
    if (!new_child_item || level == path.size() -1)
    {
        new_child_item = new QTreeWidgetItem();
        parent_item->addChild(new_child_item);
        new_child_item->setText(column, path[level]);
    }
    if (++level < path.size())
    {
        return insert_as_tree(new_child_item, column, path, level);
    }
    return new_child_item;
}

#ifdef _WIN32
int win_system(const char *command, bool hide)
{
    // Windows has a system() function which works, but it opens a command prompt window.
    unsigned long       ret_val {0};
    PROCESS_INFORMATION process_info = {0};
    STARTUPINFOA        startup_info = {0};

    std::string tmp_command = "/c ";
    tmp_command += command;

    startup_info.cb = sizeof(STARTUPINFOA);
    size_t cmd_exe_path_size = 0;
    char* cmd_exe_path_ptr =nullptr;
    _dupenv_s(&cmd_exe_path_ptr, &cmd_exe_path_size, "COMSPEC");
    _flushall();  // required for Windows system() calls, probably a good idea here too

    if (CreateProcessA(cmd_exe_path_ptr, (LPSTR)tmp_command.c_str(), NULL, NULL, 0, hide ? CREATE_NO_WINDOW:0, NULL, NULL, &startup_info, &process_info))
    {
        WaitForSingleObject(process_info.hProcess, INFINITE);
        GetExitCodeProcess(process_info.hProcess, &ret_val);
        CloseHandle(process_info.hProcess);
        CloseHandle(process_info.hThread);
    }
    else
    {
        ret_val = GetLastError();
    }

    free(cmd_exe_path_ptr);
    return(ret_val);
}
#endif

#ifdef USE_BOOST
boost::function<void (const QString &)> g_test_command_only;
#else
std::function<void (const QString &)> g_test_command_only;
#endif

/// @brief executes a system command and returns result string
/// @param command the command to be executed
/// @param aResultText result of the command
/// @param hide hides the command console (only windows)
/// @param emit_file_path emits the temp file path to gather result asynchroneously
/// @returns success of command execution (0 = success, !0 = error)
#ifdef USE_BOOST
int execute(const QString& command, QString& aResultText, bool hide, boost::function<void (const QString &)> emit_file_path)
#else
int execute(const QString& command, QString& aResultText, bool hide, std::function<void (const QString &)> emit_file_path)
#endif
{
    if (g_test_command_only)
    {
        g_test_command_only(command);
        aResultText = " -> Testing command only!";
        return -1;
    }

//QT_DEPRECATED_SINCE(5, 15)
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
    static QRandomGenerator rg(123);
    QDir fTemp = QDir::tempPath() + "/cmd_" + QString::number(rg.generate()) + "_result.tmp";
#else
    QDir fTemp = QDir::tempPath() + "/cmd_" + QString::number(qrand()) + "_result.tmp";
#endif
    QString fTempResultFileNameAndPath = fTemp.path();
    QString system_cmd = command + " > " + fTempResultFileNameAndPath;
#ifdef __linux__
    system_cmd += " 2>&1 ";
#endif

    if (emit_file_path)
    {
        emit_file_path(fTempResultFileNameAndPath);
    }


#ifdef _WIN32
    auto fResult = win_system(system_cmd.toStdString().c_str(), hide);
#else
    auto fResult = system(system_cmd.toStdString().c_str());

    UNUSED(hide);

#ifndef __linux__
    if (fResult != NoError)
    {
        system_cmd = command + " 2>> " + fTempResultFileNameAndPath;
        fResult = system(system_cmd.toStdString().c_str());
    }
#endif
#endif

    if (emit_file_path)
    {
        QThread::msleep(150);
        emit_file_path("");
        return fResult;
    }
#if 1
    QFile file(fTempResultFileNameAndPath);
    if (file.open(QIODevice::ReadOnly))
    {
        aResultText = file.readAll();
        if (aResultText.indexOf("\r") != -1)
        {
            aResultText.replace("\r", "");
        }
        if (fResult != NoError)
        {
            aResultText += QObject::tr("\nError occurred executing command: %1").arg(fResult);
            if (fResult == ErrorNumberInErrno)
            {
                aResultText += QObject::tr("\nError number : %1").arg((int)errno);
                aResultText += QObject::tr("%1").arg(get_errno_text());
            }
        }
        file.close();
    }
#else
    std::ostringstream fStringStream;
    std::ifstream fFile(fTempResultFileNameAndPath.toStdString());
    fStringStream << fFile.rdbuf();
    std::string fStreamString = fStringStream.str();
    if (fResult != NoError)
    {
        fStreamString += QObject::tr("\nError occurred executing command: %1").arg(fResult).toStdString();
        if (fResult == ErrorNumberInErrno)
        {
            fStreamString += QObject::tr("\nError number : %1").arg((int)errno).toStdString();
        }
    }
    boost::algorithm::trim_right(fStreamString);
    aResultText = fStreamString.c_str();
#endif

    if (!fTemp.remove(fTemp.path()))
    {
        TRACEX(Logger::error, "Could not delete temporary file " << fTempResultFileNameAndPath);
    }

    return fResult;
}

/**
 * @brief Displays a message box requesting user confirmation or input.
 *
 * Displays a configurable message box based on the supplied message text. Depending on the parameters and the contents of @p aMessageBoxText,
 * the function either:
 * - Displays a standard QMessageBox with configurable buttons.
 * - Displays a QInputDialog allowing the user to enter or select a file name.
 * - Returns immediately with QMessageBox::Yes if no custom command message
 *   box is required.
 *
 * The message text can contain multiple semicolon-separated sections:
 * - The first section defines the message box title/text and supports formatting with @p aFileTypeName.
 * - The second section (if present) defines the informative text and supports formatting with @p aFileName and @p aFileTypeName.
 * - Subsequent sections can define predefined file name choices.
 *
 * If text editing is enabled, the user can enter or select a file name.
 * The selected or entered value is stored in @p aFileName.
 *
 * @param aMessageBoxText
 *        Message box configuration string. Sections are separated by semicolons. The first section defines the main message, the
 *        optional second section defines the informative text, and subsequent sections can provide predefined file name choices.
 *        If the value equals ActionList::sNoCustomCommandMessageBox, no message box is displayed.
 *
 * @param aFileTypeName
 *        File type description used to format the main message and, where applicable, the informative text.
 *
 * @param aFileName
 *        Input/output parameter containing the current file name. It is used as the initial value for text input and as a
 *        formatting argument for the informative text. If the user enters or selects a new value, this parameter is updated.
 *        It can also be initialized from the third message text section.
 *
 * @param aIsFile
 *        Specifies which standard buttons are displayed in the confirmation message box:
 *        - to_one: Yes and No buttons.
 *        - to_all: YesToAll and NoToAll buttons.
 *        - to_all_or_one: YesToAll, Yes and No buttons.
 *
 *        The corresponding Yes or YesToAll button is configured
 *        as the default button.
 *
 * @param aEditText
 *        Determines whether the file name can be edited in the input dialog. If true, a text input dialog allows the user to enter
 *        a file name. If predefined choices are available, an editable or non-editable selection dialog is displayed according to
 *        this parameter.
 *
 * @param sizes
 *        Optional dialog layout sizing information. If the list contains exactly two elements, the first element is used
 *        as the width of an additional horizontal spacer in the standard message box layout. Otherwise, this parameter
 *        has no effect.
 *
 * @return QMessageBox::StandardButton
 *         Returns the result of the user's interaction:
 *         - QMessageBox::Yes: The user confirmed the operation or no custom command message box was required.
 *         - QMessageBox::YesToAll: The user selected the YesToAll button.
 *         - QMessageBox::No: The user declined the operation or cancelled the input dialog.
 *         - QMessageBox::Apply | QMessageBox::Yes: The user successfully entered or selected a non-empty file name.
 *
 * @note The message box is positioned on the same screen as the application using ensure_dialog_on_same_screen().
 *
 * @note When an input dialog is displayed, an empty input or cancellation results in QMessageBox::No.
 */
int callMessageBox(QWidget* parent, const QString& fMessageBoxText, const QString& fFileTypeName, const QString& fFileName, msg_box_buttons aIsFile, bool aEditText, const QList<int> &sizes)
{
    QString file_name(fFileName);
    return callMessageBox(parent, fMessageBoxText, fFileTypeName, file_name, aIsFile, aEditText, sizes);
}


int callMessageBox(QWidget* parent, const QString& aMessageBoxText, const QString& aFileTypeName, QString& aFileName, msg_box_buttons aIsFile, bool aEditText, const QList<int> &sizes)
{
    if (aMessageBoxText != ActionList::sNoCustomCommandMessageBox)
    {
        enum e { text1, text2, text3, text1_size=text2, text2_size=text3, text3_size};
        QStringList fTextList = aMessageBoxText.split(";");
        const QString& text_1        = fTextList[text1];
        QString message_text;
        QString informative_text;
        switch (fTextList.size())
        {
        case text1_size:
            message_text = QObject::tr(text_1.toStdString().c_str()).arg(aFileTypeName);
            informative_text = aFileName;
            break;
        default:
            message_text = QObject::tr(text_1.toStdString().c_str()).arg(aFileTypeName);
            informative_text = QObject::tr(fTextList[text2].toStdString().c_str()).arg(aFileName, aFileTypeName);
            break;
        }

        if ((aEditText && fTextList.size() == text3_size) || fTextList.size() > text3_size)
        {
            bool ok;
            if (fTextList[text3].size())
            {
                aFileName = fTextList[text3];
            }
            if (fTextList.size() > text3_size) /// combo box selection and input
            {
                QStringList items;
                for (int i=text3; i<fTextList.size(); ++i)
                {
                    items.append(fTextList[i]);
                }

                QString text = QInputDialog::getItem(parent, message_text, informative_text, items, 0, aEditText, &ok);
                if (ok && !text.isEmpty())
                {
                    aFileName = text;
                    return QMessageBox::Apply|QMessageBox::Yes;
                }
            }
            else /// text input
            {
                QString text = QInputDialog::getText(parent, message_text, informative_text, QLineEdit::Normal, aFileName, &ok);
                if (ok && !text.isEmpty())
                {
                    aFileName = text;
                    return QMessageBox::Apply|QMessageBox::Yes;
                }
            }
            return QMessageBox::No;
        }
        else
        {
            QMessageBox fRequestMessage;
            fRequestMessage.setText(message_text);
            fRequestMessage.setInformativeText(informative_text);
            QMessageBox::StandardButtons standard_buttons = QMessageBox::NoButton;
            QMessageBox::StandardButton  default_button   = QMessageBox::NoButton;
            switch (aIsFile)
            {
            case to_one:
                standard_buttons = QMessageBox::Yes | QMessageBox::No;
                default_button   = QMessageBox::Yes;
                break;
            case to_all:
                standard_buttons = QMessageBox::YesToAll | QMessageBox::NoToAll;
                default_button   = QMessageBox::YesToAll;
                break;
            case to_all_or_one:
                standard_buttons = QMessageBox::YesToAll |QMessageBox::Yes | QMessageBox::No;
                default_button   = QMessageBox::Yes;
                break;
            }

            fRequestMessage.setStandardButtons(standard_buttons);
            fRequestMessage.setDefaultButton(default_button);

            if (sizes.size() == 2)
            {
                QSpacerItem* horizontalSpacer = new QSpacerItem(sizes[0], 0, QSizePolicy::Minimum, QSizePolicy::Expanding);
                QGridLayout* layout = (QGridLayout*)fRequestMessage.layout();
                layout->addItem(horizontalSpacer, layout->rowCount(), 0, 1, layout->columnCount());
            }
            ensure_dialog_on_same_screen(&fRequestMessage);
            return fRequestMessage.exec();
        }
    }
    return QMessageBox::Yes;
}

bool isMessageBoxNo(int msg)
{
    return msg == QMessageBox::No || msg == QMessageBox::NoToAll;
}

const char* getLineFeed()
{
#ifdef __linux__
    return  "\n";
#else
    return "\r\n";
#endif
}


QTreeWidgetHook::QTreeWidgetHook()
{

}

QModelIndex QTreeWidgetHook::indexFromItem(QTreeWidgetItem *item, int column) const
{
    return QTreeWidget::indexFromItem(item, column);
}

QTreeWidgetItem * QTreeWidgetHook::itemFromIndex(const QModelIndex &index) const
{
    return QTreeWidget::itemFromIndex(index);
}

QAbstractItemModelHook::QAbstractItemModelHook()
{

}

QModelIndexList QAbstractItemModelHook::persistentIndexList() const
{
    return QAbstractItemModel::persistentIndexList();
}


void set_widget_and_action_enabled(QWidget* widget, bool enabled, int action_index)
{
    if (widget)
    {
        auto actions = widget->actions();
        if (action_index < actions.size())
        {
            actions[action_index]->setEnabled(enabled);
        }
        widget->setEnabled(enabled);
    }
}


ColorSelector::ColorSelector(Qt::GlobalColor first_color ) :
    m_first_color(first_color),  m_current_color(first_color)
{
}

QColor ColorSelector::get_color_and_increment(ulong* color_enum)
{
    QColor color(m_current_color);
    if (color_enum)
    {
        *color_enum = m_current_color;
    }
    m_current_color = static_cast<Qt::GlobalColor>(m_current_color + 1);
    while (m_unapplied_color.contains(m_current_color))
    {
        m_current_color = static_cast<Qt::GlobalColor>(m_current_color + 1);
    }
    if (m_current_color == Qt::transparent)
    {
        m_current_color = m_first_color;
    }
    return color;
}

void   ColorSelector::unapply_color(Qt::GlobalColor not_wanted)
{
    m_unapplied_color.append(not_wanted);
}

bool ColorSelector::m_dark_mode = false;

void ColorSelector::set_dark_mode(bool dark)
{
    m_dark_mode = dark;
}

bool ColorSelector::is_dark_mode()
{
    return m_dark_mode;
}

LinkFilter::LinkFilter(QObject *parent) : QObject(parent)
{

}

bool LinkFilter::eventFilter(QObject *, QEvent *event)
{
    if (event->type() == QEvent::WhatsThisClicked)
    {
        QWhatsThisClickedEvent* wtcEvent = static_cast<QWhatsThisClickedEvent*>(event);
        Q_EMIT linkClicked(wtcEvent->href());
        return true;
    }
    return false;
}

void ensure_dialog_on_same_screen(QWidget *widget, QWidget *reference)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    QString from;
    QScreen *screen = nullptr;
    if (!reference)
    {
        reference = dynamic_cast<QWidget*>(widget->parent());
        from = "parent";
    }
    if (!reference)
    {
        screen = QGuiApplication::topLevelWindows().first()->screen();
        from = "topLevelWindows first screen";
    }
    else if (reference->windowHandle())
    {
        screen = reference->windowHandle()->screen();
        from = "reference windowHandle screen";
    }

    if (!screen)
    {
        screen = QGuiApplication::screenAt(QCursor::pos());
        from = "screenAt QCursor pos";
    }

    if (!screen)
    {
        screen = QGuiApplication::primaryScreen();
        from = "primaryScreen";
    }
    if (screen)
    {
        QRect geom = screen->availableGeometry(); // excludes taskbar, etc.
        if (!geom.contains(widget->rect().center()))
        {
#if 0
            auto dlg = reinterpret_cast<QDialog*>(widget);
            if (dlg)
            {
                // 4️⃣ Ensure the dialog is a top‑level window
                dlg->setWindowFlag(Qt::Window);           // make sure it has a native window
                dlg->windowHandle()->setScreen(screen);   // Qt 6 API – forces screen
            }
#endif
            QPoint move_pt = geom.center() - widget->rect().center();
            TRACEX(Logger::debug, "move widget by (" << move_pt.x() << ", " << move_pt.y() << " from " << from);
            widget->move(move_pt);
        }
    }
#else
    (void)(widget);
    (void)(reference);
#endif
}

QPoint check_screen_position(QPoint pos, bool add_offset, QWidget* map_to_global)
{
    QPoint menu_offset(5, 0);
    if (map_to_global)
    {
        pos = map_to_global->mapToGlobal(pos);
    }
    if (add_offset)
    {
        pos += menu_offset;
    }
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    QString from;
    QScreen *screen = nullptr;
    if (!map_to_global)
    {
        screen = QGuiApplication::topLevelWindows().first()->screen();
        from = "topLevelWindows first screen";
    }
    else if (map_to_global->windowHandle())
    {
        screen = map_to_global->windowHandle()->screen();
        from = "map_to_global windowHandle screen";
    }

    if (!screen)
    {
        screen = QGuiApplication::screenAt(QCursor::pos());
        from = "screenAt QCursor pos (" +  QString::number(QCursor::pos().x()) + ", " + QString::number(QCursor::pos().y()) + ")";
    }

    if (screen)
    {
        if (!screen->availableGeometry().contains(pos))
        {
            pos = screen->availableGeometry().center();
            TRACEX(Logger::debug, "corrected position to (" << pos.x() << ", " << pos.y() << " from " << from);
        }
    }
#endif
    return pos;
}

/**
 * @brief Displays a modal dialog with a single-line text input and configurable buttons.
 *
 * This function creates and executes a modal dialog containing a descriptive label, a single-line text input initialized with @p initial_text, and an
 * arbitrary number of buttons specified by @p button_texts.
 *
 * The first two buttons receive the standard dialog semantics:
 * - Button at index `QDialog::Accepted` (typically `1`) acts as an **Accept**
 *   button and closes the dialog with the result `QDialog::Accepted`.
 * - Button at index `QDialog::Rejected` (typically `0`) acts as a **Reject**
 *   button and closes the dialog with the result `QDialog::Rejected`.
 *
 * All additional buttons are assigned a custom result code equal to their index in @p button_texts.
 *
 * If the dialog is accepted or closed using a custom button, the current contents of the input field are returned via @p edit_text. If the dialog
 * is rejected, @p edit_text remains unchanged.
 *
 * @param title         Window title of the dialog.
 * @param label_text    Text displayed above the input field.
 * @param initial_text  Initial contents of the input field.
 * @param button_texts  Captions of the dialog buttons. The button at index `QDialog::Rejected` is treated as the Reject button,
 *                      the button at index `QDialog::Accepted` as the Accept button, and all remaining buttons return their index
 *                      as a custom dialog result.
 * @param[out] edit_text Receives the entered text if the dialog is accepted or closed using a custom button.
 *
 * @return The dialog result code:
 *         - `QDialog::Rejected` if the Reject button was pressed.
 *         - `QDialog::Accepted` if the Accept button was pressed.
 *         - The index of the pressed button for any additional custom button.
 *
 * @note The function blocks until the dialog is closed.
 *
 * @warning The mapping of button roles relies on the numeric values of `QDialog::Accepted` and `QDialog::Rejected` (currently 1 and 0,
 *          respectively). This coupling should be kept in mind if the implementation is modified.
 */
int getInputText(const QString& title, const QString& label_text, const QString& initial_text, const QStringList& button_texts, QString& edit_text)
{
    QDialog dialog;
    dialog.setWindowTitle(title);

    auto *layout = new QVBoxLayout(&dialog);

    // Label
    auto *label = new QLabel(label_text);
    layout->addWidget(label);

    // Input field
    auto *edit = new QLineEdit;
    layout->addWidget(edit);
    edit->setText(initial_text);

    // Buttons
    auto *buttons = new QDialogButtonBox;
    int ret;
    for (ret = 0; ret < button_texts.size(); ++ret)
    {
        QDialogButtonBox::ButtonRole role = QDialogButtonBox::DestructiveRole;
        switch (ret)
        {
        case QDialog::Accepted:
            role  = QDialogButtonBox::AcceptRole;
            break;
        case QDialog::Rejected:
            role = QDialogButtonBox::RejectRole;
            break;
        }

        auto *btn = buttons->addButton(button_texts[ret], role);
        switch (role)
        {
        case QDialogButtonBox::AcceptRole:
            QObject::connect(btn, &QPushButton::clicked, &dialog, &QDialog::accept);
            break;
        case QDialogButtonBox::RejectRole:
            QObject::connect(btn, &QPushButton::clicked, &dialog, &QDialog::reject);
            break;
        case QDialogButtonBox::DestructiveRole:
            QObject::connect(btn, &QPushButton::clicked, &dialog, [&, ret]
            {
                dialog.done(ret);  // custom result code
            });
            break;
        default: break;
        }
    }

    layout->addWidget(buttons);

    // Show dialog
    dialog.exec();

    int result = dialog.result();
    switch (result)
    {
    case QDialog::Accepted:
        edit_text = edit->text();
        break;
    case QDialog::Rejected:
        break;
    default:
        edit_text = edit->text();
        break;
    }

    return result;
}

/**
 * @brief Displays a modal dialog containing a list of check boxes and configurable buttons.
 *
 * This function creates and executes a modal dialog consisting of a descriptive label, a check box for each entry in @p checkbox_texts,
 * and a configurable set of buttons specified by @p button_texts.
 *
 * The first two buttons receive the standard dialog semantics:
 * - Button at index `QDialog::Rejected` (typically `0`) acts as the **Reject**
 *   button and closes the dialog with the result `QDialog::Rejected`.
 * - Button at index `QDialog::Accepted` (typically `1`) acts as the **Accept**
 *   button and closes the dialog with the result `QDialog::Accepted`.
 *
 * All additional buttons are treated as custom buttons and close the dialog with a result code equal to their index in @p button_texts.
 *
 * If the dialog is not rejected, the check state of every check box is appended to @p checkstate in the same order as the corresponding
 * entries in @p checkbox_texts. If the dialog is rejected, @p checkstate is left unchanged.
 *
 * @param title           Window title of the dialog.
 * @param label_text      Text displayed above the list of check boxes.
 * @param checkbox_texts  Labels of the check boxes to display.
 * @param button_texts    Captions of the dialog buttons. The button at index `QDialog::Rejected` is treated as the Reject button,
 *                        the button at index `QDialog::Accepted` as the Accept button, and all remaining buttons return their index
 *                        as a custom dialog result.
 * @param[out] checkstate Receives the check state of each check box if the dialog is accepted or closed using a custom button.
 *                        The states are appended to the existing contents of the list.
 *
 * @return The dialog result code:
 *         - `QDialog::Rejected` if the Reject button was pressed.
 *         - `QDialog::Accepted` if the Accept button was pressed.
 *         - The index of the pressed button for any additional custom button.
 *
 * @note The function blocks until the dialog is closed.
 *
 * @note The contents of @p checkstate are appended to rather than replaced.
 *       Callers should clear the list before calling this function if they require only the current dialog state.
 *
 * @warning The mapping of button roles relies on the numeric values of `QDialog::Rejected` and `QDialog::Accepted` (currently 0 and 1,
 *          respectively). This dependency should be considered if the implementation is modified.
 */
int callCheckboxDialog(const QString &title, const QString &label_text, const QStringList &checkbox_texts, const QStringList &button_texts, QList<Qt::CheckState>& checkstate)
{
    QDialog dialog;
    dialog.setWindowTitle(title);
    auto *layout = new QVBoxLayout(&dialog);
    auto *label  = new QLabel(label_text);
    layout->setSpacing(0);
    layout->addWidget(label);

    int i=0;
    for (const auto& name : checkbox_texts)
    {
        QCheckBox* cb = new QCheckBox(name , &dialog);
        cb->setMaximumHeight(label->height() - 2);
        layout->addWidget(cb);
        if (i < checkstate.size())
        {
            cb->setCheckState(checkstate[i++]);
        }
    }

    auto *buttons = new QDialogButtonBox;

    for (int ret = 0; ret < button_texts.size(); ++ret)
    {
        QDialogButtonBox::ButtonRole role = QDialogButtonBox::DestructiveRole;
        switch (ret)
        {
        case QDialog::Accepted:
            role  = QDialogButtonBox::AcceptRole;
            break;
        case QDialog::Rejected:
            role = QDialogButtonBox::RejectRole;
            break;
        }

        auto *btn = buttons->addButton(button_texts[ret], role);
        switch (role)
        {
        case QDialogButtonBox::AcceptRole:
            QObject::connect(btn, &QPushButton::clicked, &dialog, &QDialog::accept);
            break;
        case QDialogButtonBox::RejectRole:
            QObject::connect(btn, &QPushButton::clicked, &dialog, &QDialog::reject);
            break;
        case QDialogButtonBox::DestructiveRole:
            QObject::connect(btn, &QPushButton::clicked, &dialog, [&, ret]
                             {
                                 dialog.done(ret);  // custom result code
                             });
            break;
        default: break;
        }
    }

    layout->addWidget(buttons);

    int result = dialog.exec();
    if (result != QDialog::Rejected)
    {
        int icheck = 0;
        for (int ichild = 0; ichild < layout->count(); ++ichild)
        {
            QWidget *widget = layout->itemAt(ichild)->widget();
            if (!widget) continue;
            QCheckBox *cb = qobject_cast<QCheckBox *>(widget);
            if (!cb) continue;
            if (icheck < checkstate.size())
            {
                checkstate[icheck++] = cb->checkState();
            }
            else
            {
                checkstate.push_back(cb->checkState());
            }
        }
    }
    return result;
}

CheckboxItemModel::CheckboxItemModel(int rows, int columns, QObject *parent):
    QStandardItemModel(rows, columns, parent),
    mChecked(0)
{
}

QVariant CheckboxItemModel::data(const QModelIndex &index, int role) const
{
    if (role == Qt::CheckStateRole && index.column() == mChecked)
    {
        return QStandardItemModel::data(index, role).toBool() ? Qt::Checked : Qt::Unchecked;
    }
    return QStandardItemModel::data(index, role);
}

void CheckboxItemModel::setCheckedColumn(int checked)
{
    mChecked = checked;
}

int CheckboxItemModel::getCheckedColumn()
{
    return mChecked;
}

