/****************************************************************************
** Meta object code from reading C++ file 'qxcbnativeinterface.h'
**
** Created by: The Qt Meta Object Compiler version 67 (Qt 5.14.2)
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include <memory>
#include "../../../XuVisionStudio/third_party/qt-xcb-plugin/qxcbnativeinterface.h"
#include <QtCore/qbytearray.h>
#include <QtCore/qmetatype.h>
#if !defined(Q_MOC_OUTPUT_REVISION)
#error "The header file 'qxcbnativeinterface.h' doesn't include <QObject>."
#elif Q_MOC_OUTPUT_REVISION != 67
#error "This file was generated using the moc from 5.14.2. It"
#error "cannot be used with the include files from this version of Qt."
#error "(The moc has changed too much.)"
#endif

QT_BEGIN_MOC_NAMESPACE
QT_WARNING_PUSH
QT_WARNING_DISABLE_DEPRECATED
struct qt_meta_stringdata_QXcbNativeInterface_t
{
    QByteArrayData data[11];
    char stringdata0[149];
};

#define QT_MOC_LITERAL(idx, ofs, len) \
    Q_STATIC_BYTE_ARRAY_DATA_HEADER_INITIALIZER_WITH_OFFSET(len, \
    qptrdiff(offsetof(qt_meta_stringdata_QXcbNativeInterface_t, stringdata0) + ofs \
        - idx * sizeof(QByteArrayData)) \
    )
static const qt_meta_stringdata_QXcbNativeInterface_t qt_meta_stringdata_QXcbNativeInterface = {
    {
        QT_MOC_LITERAL(0, 0, 19), // "QXcbNativeInterface"
        QT_MOC_LITERAL(1, 20, 23), // "systemTrayWindowChanged"
        QT_MOC_LITERAL(2, 44, 0), // ""
        QT_MOC_LITERAL(3, 45, 8), // "QScreen*"
        QT_MOC_LITERAL(4, 54, 6), // "screen"
        QT_MOC_LITERAL(5, 61, 27), // "dumpConnectionNativeWindows"
        QT_MOC_LITERAL(6, 89, 21), // "const QXcbConnection*"
        QT_MOC_LITERAL(7, 111, 10), // "connection"
        QT_MOC_LITERAL(8, 122, 3), // "WId"
        QT_MOC_LITERAL(9, 126, 4), // "root"
        QT_MOC_LITERAL(10, 131, 17) // "dumpNativeWindows"

    },
    "QXcbNativeInterface\0systemTrayWindowChanged\0"
    "\0QScreen*\0screen\0dumpConnectionNativeWindows\0"
    "const QXcbConnection*\0connection\0WId\0"
    "root\0dumpNativeWindows"
};
#undef QT_MOC_LITERAL

static const uint qt_meta_data_QXcbNativeInterface[] = {

    // content:
    8, // revision
    0, // classname
    0, 0, // classinfo
    4, 14, // methods
    0, 0, // properties
    0, 0, // enums/sets
    0, 0, // constructors
    0, // flags
    1, // signalCount

    // signals: name, argc, parameters, tag, flags
    1, 1, 34, 2, 0x06 /* Public */,

    // methods: name, argc, parameters, tag, flags
    5, 2, 37, 2, 0x02 /* Public */,
    10, 1, 42, 2, 0x02 /* Public */,
    10, 0, 45, 2, 0x22 /* Public | MethodCloned */,

    // signals: parameters
    QMetaType::Void, 0x80000000 | 3, 4,

    // methods: parameters
    QMetaType::QString, 0x80000000 | 6, 0x80000000 | 8, 7, 9,
    QMetaType::QString, 0x80000000 | 8, 9,
    QMetaType::QString,

    0 // eod
};

void QXcbNativeInterface::qt_static_metacall(QObject* _o, QMetaObject::Call _c, int _id, void** _a)
{
    if (_c == QMetaObject::InvokeMetaMethod)
    {
        auto* _t = static_cast<QXcbNativeInterface*>(_o);
        Q_UNUSED(_t)
        switch (_id)
        {
        case 0: _t->systemTrayWindowChanged((*reinterpret_cast<QScreen*(*)>(_a[1])));
            break;
        case 1:
            {
                QString _r = _t->dumpConnectionNativeWindows((*reinterpret_cast<const QXcbConnection*(*)>(_a[1])),
                                                             (*reinterpret_cast<WId(*)>(_a[2])));
                if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r);
            }
            break;
        case 2:
            {
                QString _r = _t->dumpNativeWindows((*reinterpret_cast<WId(*)>(_a[1])));
                if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r);
            }
            break;
        case 3:
            {
                QString _r = _t->dumpNativeWindows();
                if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r);
            }
            break;
        default: ;
        }
    }
    else if (_c == QMetaObject::RegisterMethodArgumentMetaType)
    {
        switch (_id)
        {
        default: *reinterpret_cast<int*>(_a[0]) = -1;
            break;
        case 0:
            switch (*reinterpret_cast<int*>(_a[1]))
            {
            default: *reinterpret_cast<int*>(_a[0]) = -1;
                break;
            case 0:
                *reinterpret_cast<int*>(_a[0]) = qRegisterMetaType<QScreen*>();
                break;
            }
            break;
        }
    }
    else if (_c == QMetaObject::IndexOfMethod)
    {
        int* result = reinterpret_cast<int*>(_a[0]);
        {
            using _t = void (QXcbNativeInterface::*)(QScreen*);
            if (*reinterpret_cast<_t*>(_a[1]) == static_cast<_t>(&QXcbNativeInterface::systemTrayWindowChanged))
            {
                *result = 0;
                return;
            }
        }
    }
}

QT_INIT_METAOBJECT const QMetaObject QXcbNativeInterface::staticMetaObject = {
    {
        QMetaObject::SuperData::link<QPlatformNativeInterface::staticMetaObject>(),
        qt_meta_stringdata_QXcbNativeInterface.data,
        qt_meta_data_QXcbNativeInterface,
        qt_static_metacall,
        nullptr,
        nullptr
    }
};


const QMetaObject* QXcbNativeInterface::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void* QXcbNativeInterface::qt_metacast(const char* _clname)
{
    if (!_clname) return nullptr;
    if (!strcmp(_clname, qt_meta_stringdata_QXcbNativeInterface.stringdata0))
        return static_cast<void*>(this);
    return QPlatformNativeInterface::qt_metacast(_clname);
}

int QXcbNativeInterface::qt_metacall(QMetaObject::Call _c, int _id, void** _a)
{
    _id = QPlatformNativeInterface::qt_metacall(_c, _id, _a);
    if (_id < 0)
        return _id;
    if (_c == QMetaObject::InvokeMetaMethod)
    {
        if (_id < 4)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 4;
    }
    else if (_c == QMetaObject::RegisterMethodArgumentMetaType)
    {
        if (_id < 4)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 4;
    }
    return _id;
}

// SIGNAL 0
void QXcbNativeInterface::systemTrayWindowChanged(QScreen* _t1)
{
    void* _a[] = {nullptr, const_cast<void*>(reinterpret_cast<const void*>(std::addressof(_t1)))};
    QMetaObject::activate(this, &staticMetaObject, 0, _a);
}

QT_WARNING_POP
QT_END_MOC_NAMESPACE