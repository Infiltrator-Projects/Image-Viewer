// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "document.hpp"
#include <infiltratr/gadtools/dialog.hpp>
#include <infiltratr/file_requester_v1.h>

Path requestFile(Window &parent,unsigned mode,const Text &title,const Path &directory,bool combined=false,const Text &suggested={});
