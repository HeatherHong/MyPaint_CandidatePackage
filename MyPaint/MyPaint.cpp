#include "pch.h"
#include "MyPaint.h"
#include "MyPaintDlg.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

BEGIN_MESSAGE_MAP(CMyPaintApp, CWinApp)
END_MESSAGE_MAP()

CMyPaintApp theApp;

CMyPaintApp::CMyPaintApp()
{
}

BOOL CMyPaintApp::InitInstance()
{
    INITCOMMONCONTROLSEX icc{};
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_WIN95_CLASSES;
    InitCommonControlsEx(&icc);

    CWinApp::InitInstance();

    // GDI+ : 크림 테마의 둥근 버튼 · 색 칸 · 캔버스 그림자를 안티앨리어싱으로 그리는 데 쓴다
    Gdiplus::GdiplusStartupInput gdiplusInput;
    if (Gdiplus::GdiplusStartup(&m_gdiplusToken, &gdiplusInput, nullptr) != Gdiplus::Ok)
    {
        m_gdiplusToken = 0;
        AfxMessageBox(_T("GDI+ 를 초기화하지 못했습니다."), MB_OK | MB_ICONERROR);
        return FALSE;
    }

    {
        // 대화 상자(와 그 안의 GDI+ 사용)는 이 블록에서 끝나고, GDI+ 종료는 ExitInstance 에서 한다
        CMyPaintDlg dlg;
        m_pMainWnd = &dlg;
        dlg.DoModal();
        m_pMainWnd = nullptr;
    }

    return FALSE;   // 대화 상자 앱: 메시지 루프를 돌지 않고 종료 (ExitInstance 는 MFC 가 호출)
}

int CMyPaintApp::ExitInstance()
{
    if (m_gdiplusToken != 0)
    {
        Gdiplus::GdiplusShutdown(m_gdiplusToken);
        m_gdiplusToken = 0;
    }
    return CWinApp::ExitInstance();
}
