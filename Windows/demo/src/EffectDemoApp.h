#pragma once

#ifndef __AFXWIN_H__
#error "include afxwin.h before this header"
#endif

#include "resource.h"

class CEffectDemoApp : public CWinApp {
public:
    CEffectDemoApp();

    BOOL InitInstance() override;

    DECLARE_MESSAGE_MAP()
};

extern CEffectDemoApp theApp;
