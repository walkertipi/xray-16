#pragma once

#include "xrUICore/Windows/UIWindow.h"
#include "xrUICore/Callbacks/UIWndCallback.h"
#include "GameTaskDefs.h"

class CUIFrameWindow;
class CUIFrameLineWnd;
class CUITabControl;
class CUIScrollView;
class CUICheckButton;
class CGameTask;

class CUISocTaskWnd final : public CUIWindow, public CUIWndCallback
{
    typedef CUIWindow inherited;

    CUICheckButton* m_primary_or_all{ nullptr };
    CUITabControl* m_filter_tab{ nullptr };
    CUIScrollView* m_task_list{ nullptr };
    CUIScrollView* m_descr_list{ nullptr };

    ETaskState m_curr_filter{ eTaskStateInProgress };
    CGameTask* m_selected_task{ nullptr };

    void ReloadTasks();
    void PopulateTaskDetails(CGameTask* task);
    void OnFilterChanged(CUIWindow* w, void* d);
    void OnPrimaryCheckClicked(CUIWindow* w, void* d);
    void OnTaskItemClicked(CUIWindow* w, void* d);
    void OnObjectiveItemClicked(CUIWindow* w, void* d);

public:
    CUISocTaskWnd();
    ~CUISocTaskWnd() override = default;

    bool Init();
    void Show(bool status) override;
    void SendMessage(CUIWindow* pWnd, s16 msg, void* pData) override;
    pcstr GetDebugType() override { return "CUISocTaskWnd"; }
};
