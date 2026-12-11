#include "StdAfx.h"
#include "UISocTaskWnd.h"
#include "UIXmlInit.h"
#include "UIHelper.h"
#include "xrUICore/Windows/UIFrameWindow.h"
#include "xrUICore/Windows/UIFrameLineWnd.h"
#include "xrUICore/TabControl/UITabControl.h"
#include "xrUICore/ScrollView/UIScrollView.h"
#include "xrUICore/Buttons/UICheckButton.h"
#include "xrUICore/Static/UIStatic.h"
#include "xrUICore/Static/UIAnimatedStatic.h"
#include "Level.h"
#include "GametaskManager.h"
#include "GameTask.h"
#include "encyclopedia_article.h"

#define PDA_EVENTS_XML "pda_events.xml"

namespace
{
class CUISocTaskItem final : public CUIStatic
{
public:
    CUISocTaskItem() : CUIStatic("CUISocTaskItem") {}
    bool OnMouseAction(float x, float y, EUIMessages mouse_action) override
    {
        if (mouse_action == WINDOW_LBUTTON_DOWN && GetMessageTarget())
        {
            GetMessageTarget()->SendMessage(this, WINDOW_LBUTTON_DOWN, nullptr);
            return true;
        }
        return CUIStatic::OnMouseAction(x, y, mouse_action);
    }
};
} // namespace

CUISocTaskWnd::CUISocTaskWnd() : CUIWindow("CUISocTaskWnd") {}

bool CUISocTaskWnd::Init()
{
    CUIXml xml;
    if (!xml.Load(CONFIG_PATH, UI_PATH, UI_PATH_DEFAULT, PDA_EVENTS_XML, false))
        return false;
    CUIXmlInit::InitWindow(xml, "main_wnd", 0, this);
    const XML_NODE main_node = xml.NavigateToNode("main_wnd", 0);
    if (!main_node)
        return false;
    xml.SetLocalRoot(main_node);

    // Left frame (task list + filter tabs)
    auto* left_frame = UIHelper::CreateStatic(xml, "left_frame", this, false);
    if (!left_frame)
        return false;
    xml.SetLocalRoot(main_node);
    CUIXmlInit::InitAutoStaticGroup(xml, "left_frame", 0, left_frame);

    xml.SetLocalRoot(main_node);
    if (auto* left_header = UIHelper::CreateFrameLine(xml, "left_frame:left_frame_header", left_frame, false))
    {
        xml.SetLocalRoot(main_node);
        if (xml.NavigateToNode("left_frame:left_frame_header:anim_static"))
        {
            auto* anim = xr_new<CUIAnimatedStatic>();
            left_header->AttachChild(anim);
            anim->SetAutoDelete(true);
            CUIXmlInit::InitAnimatedStatic(xml, "left_frame:left_frame_header:anim_static", 0, anim);
        }
    }

    // After initializing the window, add these constraints
    const float max_width = 600.f;  // Reasonable PDA width
    const float max_height = 400.f; // Reasonable PDA height

    // Constrain the window size - MOVED OUTSIDE THE IF BLOCK
    if (this->GetWidth() > max_width)
        this->SetWidth(max_width);
    if (this->GetHeight() > max_height)
        this->SetHeight(max_height);

    xml.SetLocalRoot(main_node);
    m_primary_or_all = UIHelper::CreateCheck(xml, "left_frame:primary_or_all", left_frame, false);
    if (m_primary_or_all)
    {
        Register(m_primary_or_all);
        AddCallback(m_primary_or_all, BUTTON_CLICKED,
                    CUIWndCallback::void_function(this, &CUISocTaskWnd::OnPrimaryCheckClicked));
    }
    xml.SetLocalRoot(main_node);
    m_filter_tab = xr_new<CUITabControl>();
    m_filter_tab->SetAutoDelete(true);
    left_frame->AttachChild(m_filter_tab);
    CUIXmlInit::InitTabControl(xml, "left_frame:filter_tab", 0, m_filter_tab, true, true);
    m_filter_tab->SetMessageTarget(this);
    xml.SetLocalRoot(main_node);
    m_task_list = xr_new<CUIScrollView>();
    m_task_list->SetAutoDelete(true);
    left_frame->AttachChild(m_task_list);
    CUIXmlInit::InitScrollView(xml, "left_frame:list", 0, m_task_list);

    // Right frame (selected task objectives + details)
    xml.SetLocalRoot(main_node);
    auto* right_frame = xr_new<CUIWindow>("right_frame");
    right_frame->SetAutoDelete(true);
    AttachChild(right_frame);
    CUIXmlInit::InitWindow(xml, "right_frame", 0, right_frame);
    xml.SetLocalRoot(main_node);
    auto* descr_view = xr_new<CUIWindow>("task_descr_view");
    descr_view->SetAutoDelete(true);
    right_frame->AttachChild(descr_view);
    CUIXmlInit::InitWindow(xml, "right_frame:task_descr_view", 0, descr_view);
    xml.SetLocalRoot(main_node);
    auto* right_main = UIHelper::CreateStatic(xml, "right_frame:task_descr_view:main_frame", descr_view, false);
    CUIWindow* descr_parent = right_main ? static_cast<CUIWindow*>(right_main) : descr_view;
    xml.SetLocalRoot(main_node);
    CUIXmlInit::InitAutoStaticGroup(xml, "right_frame:task_descr_view:main_frame", 0, descr_parent);
    xml.SetLocalRoot(main_node);
    std::ignore = UIHelper::CreateFrameLine(xml, "right_frame:task_descr_view:main_frame:header_frame_line", descr_parent, false);
    xml.SetLocalRoot(main_node);
    m_descr_list = xr_new<CUIScrollView>();
    m_descr_list->SetAutoDelete(true);
    descr_parent->AttachChild(m_descr_list);
    CUIXmlInit::InitScrollView(xml, "right_frame:task_descr_view:main_frame:scroll_view", 0, m_descr_list);

    return true;
}

void CUISocTaskWnd::Show(bool status)
{
    inherited::Show(status);
    if (status)
    {
        ReloadTasks();
    }
}

void CUISocTaskWnd::SendMessage(CUIWindow* pWnd, s16 msg, void* pData)
{
    if (msg == TAB_CHANGED && pWnd == m_filter_tab)
    {
        OnFilterChanged(pWnd, pData);
        return;
    }

    CUIWndCallback::OnEvent(pWnd, msg, pData);
    inherited::SendMessage(pWnd, msg, pData);
}

void CUISocTaskWnd::OnFilterChanged(CUIWindow*, void*)
{
    const u32 idx = m_filter_tab->GetActiveIndex();
    if (idx == 0)
        m_curr_filter = eTaskStateInProgress;
    else if (idx == 1)
        m_curr_filter = eTaskStateCompleted;
    else
        m_curr_filter = eTaskStateFail;

    m_selected_task = nullptr;
    ReloadTasks();
}

void CUISocTaskWnd::OnPrimaryCheckClicked(CUIWindow*, void*)
{
    ReloadTasks();
}

void CUISocTaskWnd::OnTaskItemClicked(CUIWindow* w, void*)
{
    CGameTask* task = Level().GameTaskManager().HasGameTask(w->WindowName(), false);
    if (!task)
        return;

    m_selected_task = task;
    if (task->GetTaskState() == eTaskStateInProgress)
        Level().GameTaskManager().SetActiveTask(task);

    ReloadTasks();
}

void CUISocTaskWnd::OnObjectiveItemClicked(CUIWindow* w, void*)
{
    if (!m_selected_task)
        return;

    const TASK_OBJECTIVE_ID obj_id = static_cast<TASK_OBJECTIVE_ID>(atoi(w->WindowName().c_str()));
    if (obj_id > 0 && obj_id < m_selected_task->GetObjectivesCount(false))
    {
        m_selected_task->SetActiveObjective(obj_id);
        Level().GameTaskManager().SetActiveTask(m_selected_task);
        PopulateTaskDetails(m_selected_task);
    }
}

void CUISocTaskWnd::ReloadTasks()
{
    if (!m_task_list)
        return;

    m_task_list->Clear();

    const bool only_storyline = m_primary_or_all && m_primary_or_all->GetCheck();
    CGameTask* active_task = Level().GameTaskManager().ActiveTask();
    CGameTask* first_matching = nullptr;
    bool selected_still_valid = false;

    // Calculate constrained width for task list
    const float max_width = 600.f;
    const float item_width = _min(this->GetWidth() - 40.f, max_width - 40.f);

    const auto& tasks = Level().GameTaskManager().GetGameTasks();
    for (const auto& key : tasks)
    {
        CGameTask* task = key.game_task;
        if (!task || task->GetTaskState() != m_curr_filter)
            continue;

        if (only_storyline && task->GetTaskType() != eTaskTypeStoryline)
            continue;

        if (!first_matching)
            first_matching = task;
        if (task == m_selected_task)
            selected_still_valid = true;

        auto* item = xr_new<CUISocTaskItem>();
        item->SetWndSize({ item_width, 24.f });
        item->SetTextComplexMode(true);
        item->TextItemControl()->SetFont(UI().Font().pFontLetterica18Russian);

        const bool is_tracked = (task == active_task);
        const bool is_selected = (task == m_selected_task);
        if (is_selected)
            item->TextItemControl()->SetTextColor(color_rgba(255, 215, 0, 255));
        else if (is_tracked)
            item->TextItemControl()->SetTextColor(color_rgba(231, 168, 12, 255));
        else
            item->TextItemControl()->SetTextColor(color_rgba(200, 200, 200, 255));

        string256 buf;
        xr_sprintf(buf, "%s%s", is_tracked ? ">" : "  ", StringTable().translate(task->m_Title.c_str()).c_str());
        item->TextItemControl()->SetText(buf);
        item->AdjustHeightToText();
        item->SetWidth(item_width);
        item->SetHeight(_max(item->GetHeight() + 6.f, 22.f));
        item->SetWindowName(task->m_ID.c_str());
        item->SetMessageTarget(this);

        Register(item);
        AddCallback(item, WINDOW_LBUTTON_DOWN,
                    CUIWndCallback::void_function(this, &CUISocTaskWnd::OnTaskItemClicked));

        m_task_list->AddWindow(item, true);
    }

    if (!selected_still_valid)
        m_selected_task = (active_task && active_task->GetTaskState() == m_curr_filter) ? active_task : first_matching;

    m_task_list->ScrollToBegin();
    PopulateTaskDetails(m_selected_task);
}

void CUISocTaskWnd::PopulateTaskDetails(CGameTask* task)
{
    if (!m_descr_list)
        return;

    m_descr_list->Clear();
    if (!task)
        return;

    // Calculate constrained width for child elements
    const float max_width = 600.f;
    const float max_height = 400.f;
    const float width = _min(this->GetWidth() - 40.f, max_width - 40.f); // Account for margins
    const float height = _min(this->GetHeight() - 60.f, max_height - 60.f); // Account for margins and header

    // Task Title
    auto* title_wnd = xr_new<CUIStatic>("task_title");
    title_wnd->SetWndSize({ width, 24.f });
    title_wnd->SetTextComplexMode(true);
    title_wnd->TextItemControl()->SetFont(UI().Font().pFontLetterica18Russian);
    title_wnd->TextItemControl()->SetTextColor(color_rgba(231, 168, 12, 255));
    title_wnd->TextItemControl()->SetTextST(task->m_Title.c_str());
    title_wnd->AdjustHeightToText();
    title_wnd->SetWidth(width);
    title_wnd->SetHeight(title_wnd->GetHeight() + 8.f);
    m_descr_list->AddWindow(title_wnd, true);

    // Sub-objectives (1..N)
    const TASK_OBJECTIVE_ID count = task->GetObjectivesCount(false);
    const TASK_OBJECTIVE_ID active_obj = task->ActiveObjectiveIdx();
    for (TASK_OBJECTIVE_ID i = 1; i < count; ++i)
    {
        const SGameTaskObjective& obj = task->Objective(i);
        if (!obj.m_Description.size())
            continue;

        auto* obj_wnd = xr_new<CUISocTaskItem>();
        obj_wnd->SetWndSize({ width, 20.f });
        obj_wnd->SetTextComplexMode(true);
        obj_wnd->TextItemControl()->SetFont(UI().Font().pFontLetterica16Russian);

        const bool is_active_obj = (task->GetTaskState() == eTaskStateInProgress && active_obj == i);
        pcstr prefix = is_active_obj ? ">[ ] " : "  [ ] ";
        u32 color = is_active_obj ? color_rgba(255, 215, 0, 255) : color_rgba(220, 220, 220, 255);
        if (obj.GetTaskState() == eTaskStateCompleted)
        {
            prefix = "  [+] ";
            color = color_rgba(80, 220, 80, 255);
        }
        else if (obj.GetTaskState() == eTaskStateFail)
        {
            prefix = "  [x] ";
            color = color_rgba(220, 70, 70, 255);
        }

        string512 buf;
        xr_sprintf(buf, "%s%s", prefix, StringTable().translate(obj.m_Description.c_str()).c_str());
        obj_wnd->TextItemControl()->SetText(buf);
        obj_wnd->TextItemControl()->SetTextColor(color);
        obj_wnd->AdjustHeightToText();
        obj_wnd->SetWidth(width);
        obj_wnd->SetHeight(obj_wnd->GetHeight() + 4.f);

        // Fixed: Use xr_sprintf to convert integer to string
        string512 name_buf;
        xr_sprintf(name_buf, "%d", i);
        obj_wnd->SetWindowName(name_buf);

        obj_wnd->SetMessageTarget(this);
        Register(obj_wnd);
        AddCallback(obj_wnd, WINDOW_LBUTTON_DOWN,
                    CUIWndCallback::void_function(this, &CUISocTaskWnd::OnObjectiveItemClicked));

        m_descr_list->AddWindow(obj_wnd, true);
    }

    // Task Description
    if (!task->m_Description.empty())
    {
        auto* desc_wnd = xr_new<CUIStatic>("task_article");
        desc_wnd->SetWndSize({ width, 20.f });
        desc_wnd->SetTextComplexMode(true);
        desc_wnd->TextItemControl()->SetFont(UI().Font().pFontLetterica16Russian);
        desc_wnd->TextItemControl()->SetTextColor(color_rgba(220, 220, 220, 255));
        desc_wnd->TextItemControl()->SetTextST(task->m_Description.c_str());
        desc_wnd->AdjustHeightToText();
        desc_wnd->SetWidth(width);
        desc_wnd->SetHeight(desc_wnd->GetHeight() + 4.f);

        m_descr_list->AddWindow(desc_wnd, true);
    }

    // Constrain the description list size
    if (m_descr_list)
    {
        m_descr_list->SetWndSize({width, height});
    }

    m_descr_list->ScrollToBegin();
}
