#pragma once

#include <Windows.h>
#include <algorithm>
#include <vector>

#include "Resource.h"

// Keeps a dialog inside the monitor work area. If the designed content is
// taller than the available space, it scrolls rather than overlapping controls.
class DialogViewport final
{
public:
	void capture( HWND window )
	{
		window_ = window;
		anchors_.clear();
		contentHeight_ = 0;
		scrollOffset_ = 0;
		RECT client{};
		if( !GetClientRect( window, &client ) ) return;
		baseClientWidth_ = client.right - client.left;
		baseClientHeight_ = client.bottom - client.top;
		contentHeight_ = baseClientHeight_;
		RECT outer{};
		if( GetWindowRect( window, &outer ) )
		{
			minWindowWidth_ = outer.right - outer.left;
			minWindowHeight_ = outer.bottom - outer.top;
		}
		EnumChildWindows( window, []( HWND child, LPARAM parameter ) -> BOOL
		{
			auto* self = reinterpret_cast<DialogViewport*>( parameter );
			RECT rect{};
			if( !GetWindowRect( child, &rect ) ) return TRUE;
			MapWindowPoints( HWND_DESKTOP, self->window_, reinterpret_cast<POINT*>( &rect ), 2 );
			const int id = GetDlgCtrlID( child );
			const int width = rect.right - rect.left;
			const int height = rect.bottom - rect.top;
			const int rightGap = self->baseClientWidth_ - rect.right;
			wchar_t className[64]{};
			const bool isStatic = GetClassNameW( child, className, 64 ) > 0 &&
				lstrcmpW( className, L"Static" ) == 0;
			Anchor anchor;
			anchor.hwnd = child;
			anchor.original = rect;
			anchor.growRight = width * 10 >= self->baseClientWidth_ * 9 ||
				id == IDC_PATH_MEDIA || id == IDC_PATH_RESULT || id == IDC_VAD_MODEL ||
				id == IDC_RESULT_SUMMARY || id == IDC_QUEUE_LIST || id == IDC_TRANSCRIBE_PROGRESS ||
				id == IDC_ENGINE_READINESS || id == IDC_QUEUE_GROUP || id == IDC_ENGINE_SELECTION ||
				id == IDC_MODEL_DESC || id == IDC_USE_INPUT_FOLDER || id == IDC_AUTO_OPEN_EDITOR ||
				id == IDC_OUTPUT_FORMAT;
			anchor.anchorRight = !anchor.growRight && ( rightGap <= 20 ||
				id == IDC_REFINE_TERMS || id == IDC_REVIEW_AUDIO || id == IDC_BACK );
			anchor.growBottom = id == IDC_QUEUE_LIST || id == IDC_QUEUE_GROUP ||
				( isStatic && height >= 100 );
			anchor.anchorBottom = !anchor.growBottom &&
				( rect.bottom >= self->baseClientHeight_ - 34 ||
					id == IDC_QUEUE_ADD || id == IDC_QUEUE_START || id == IDC_QUEUE_CANCEL ||
					( isStatic && self->baseClientHeight_ - rect.bottom < 60 ) );
			self->contentHeight_ = ( std::max )( self->contentHeight_, rect.bottom + 8 );
			self->anchors_.push_back( anchor );
			return TRUE;
		}, reinterpret_cast<LPARAM>( this ) );
	}

	void fitWindowToWorkArea( HWND window ) const
	{
		MONITORINFO info{}; info.cbSize = sizeof( info );
		const HMONITOR monitor = MonitorFromWindow( window, MONITOR_DEFAULTTONEAREST );
		if( monitor == nullptr || !GetMonitorInfoW( monitor, &info ) ) return;
		RECT outer{}; if( !GetWindowRect( window, &outer ) ) return;
		const int workWidth = info.rcWork.right - info.rcWork.left;
		const int workHeight = info.rcWork.bottom - info.rcWork.top;
		const int width = ( std::min )( outer.right - outer.left, ( std::max )( 320, workWidth - 8 ) );
		const int height = ( std::min )( outer.bottom - outer.top, ( std::max )( 320, workHeight - 8 ) );
		const int x = ( std::max )( info.rcWork.left, ( std::min )( outer.left, info.rcWork.right - width ) );
		const int y = ( std::max )( info.rcWork.top, ( std::min )( outer.top, info.rcWork.bottom - height ) );
		if( width != outer.right - outer.left || height != outer.bottom - outer.top ||
			x != outer.left || y != outer.top )
			SetWindowPos( window, nullptr, x, y, width, height, SWP_NOZORDER | SWP_NOACTIVATE );
	}

	void updateVerticalScrollBar( HWND window )
	{
		RECT client{}; if( !GetClientRect( window, &client ) ) return;
		const int page = ( std::max )( 0, client.bottom - client.top );
		const int maximumOffset = ( std::max )( 0, contentHeight_ - page );
		if( scrollOffset_ > maximumOffset ) { scrollTo( window, maximumOffset ); return; }
		SCROLLINFO info{}; info.cbSize = sizeof( info );
		info.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
		info.nMin = 0; info.nMax = ( std::max )( 0, contentHeight_ - 1 );
		info.nPage = static_cast<UINT>( page ); info.nPos = scrollOffset_;
		SetScrollInfo( window, SB_VERT, &info, TRUE );
	}

	LRESULT onSize( HWND window, WPARAM wParam, LPARAM lParam )
	{
		if( anchors_.empty() || baseClientWidth_ <= 0 || wParam == SIZE_MINIMIZED ) return 0;
		const int dx = static_cast<int>( LOWORD( lParam ) ) - baseClientWidth_;
		const int dy = static_cast<int>( HIWORD( lParam ) ) - baseClientHeight_;
		for( const auto& anchor : anchors_ )
		{
			RECT rect = anchor.original;
			if( anchor.growRight ) rect.right += dx;
			else if( anchor.anchorRight ) { rect.left += dx; rect.right += dx; }
			rect.top -= scrollOffset_; rect.bottom -= scrollOffset_;
			if( dy > 0 )
			{
				if( anchor.growBottom ) rect.bottom += dy;
				else if( anchor.anchorBottom ) { rect.top += dy; rect.bottom += dy; }
			}
			if( rect.right - rect.left < 8 ) rect.right = rect.left + 8;
			if( rect.bottom - rect.top < 8 ) rect.bottom = rect.top + 8;
			SetWindowPos( anchor.hwnd, nullptr, rect.left, rect.top,
				rect.right - rect.left, rect.bottom - rect.top, SWP_NOZORDER | SWP_NOACTIVATE );
		}
		if( dy > 0 ) contentHeight_ = ( std::max )( contentHeight_, baseClientHeight_ + dy );
		updateVerticalScrollBar( window );
		return 0;
	}

	LRESULT onGetMinMaxInfo( HWND window, LPARAM lParam ) const
	{
		if( minWindowWidth_ > 0 && minWindowHeight_ > 0 )
		{
			auto* info = reinterpret_cast<MINMAXINFO*>( lParam );
			info->ptMinTrackSize.x = ( std::max )( 420, minWindowWidth_ * 3 / 4 );
			MONITORINFO monitorInfo{}; monitorInfo.cbSize = sizeof( monitorInfo );
			const HMONITOR monitor = MonitorFromWindow( window, MONITOR_DEFAULTTONEAREST );
			const int workHeight = monitor != nullptr && GetMonitorInfoW( monitor, &monitorInfo )
				? monitorInfo.rcWork.bottom - monitorInfo.rcWork.top : minWindowHeight_;
			info->ptMinTrackSize.y = ( std::max )( 320,
				( std::min )( minWindowHeight_ * 3 / 4, workHeight - 8 ) );
		}
		return 0;
	}

	LRESULT onVScroll( HWND window, WPARAM wParam )
	{
		SCROLLINFO info{}; info.cbSize = sizeof( info ); info.fMask = SIF_ALL;
		GetScrollInfo( window, SB_VERT, &info );
		int position = info.nPos;
		switch( LOWORD( wParam ) )
		{
		case SB_LINEUP: position -= 40; break;
		case SB_LINEDOWN: position += 40; break;
		case SB_PAGEUP: position -= static_cast<int>( info.nPage ); break;
		case SB_PAGEDOWN: position += static_cast<int>( info.nPage ); break;
		case SB_TOP: position = info.nMin; break;
		case SB_BOTTOM: position = info.nMax; break;
		case SB_THUMBTRACK:
		case SB_THUMBPOSITION: position = info.nTrackPos; break;
		default: return 0;
		}
		scrollTo( window, position );
		return 0;
	}

	LRESULT onMouseWheel( HWND window, WPARAM wParam )
	{
		const int delta = GET_WHEEL_DELTA_WPARAM( wParam );
		if( delta != 0 ) scrollTo( window, scrollOffset_ - ( delta / WHEEL_DELTA ) * 48 );
		return 0;
	}

private:
	struct Anchor
	{
		HWND hwnd = nullptr;
		RECT original{};
		bool growRight = false;
		bool anchorRight = false;
		bool growBottom = false;
		bool anchorBottom = false;
	};
	void scrollTo( HWND window, int position )
	{
		RECT client{}; if( !GetClientRect( window, &client ) ) return;
		const int maximumOffset = ( std::max )( 0, contentHeight_ - ( client.bottom - client.top ) );
		const int next = ( std::max )( 0, ( std::min )( position, maximumOffset ) );
		if( next != scrollOffset_ )
		{
			const int delta = scrollOffset_ - next;
			scrollOffset_ = next;
			ScrollWindowEx( window, 0, delta, nullptr, nullptr, nullptr, nullptr,
				SW_SCROLLCHILDREN | SW_INVALIDATE );
		}
		updateVerticalScrollBar( window );
	}
	HWND window_ = nullptr;
	std::vector<Anchor> anchors_;
	int baseClientWidth_ = 0, baseClientHeight_ = 0;
	int minWindowWidth_ = 0, minWindowHeight_ = 0;
	int contentHeight_ = 0, scrollOffset_ = 0;
};
