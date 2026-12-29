#pragma once
#include "BootUi.h"

enum class CartSave { Unknown, Sram32, Flash64, Flash128, Eeprom };
enum class BackupResult { Ok, WrongCart, Unsupported, ReadError, SdError, Full, VerifyError };

CartSave scanSaveTag(const Slot2CartInfo& cart);
BackupResult backupCart(const Slot2CartInfo& cart, CartSave kind, char (&path)[48]);
