#pragma once

#include "stdafx.h"
#include "AudioReview.h"
#include "Win11Chrome.h"

#include <mmsystem.h>
#include <string>
#include <vector>

// The audio-review window is a focused UI component. TranscribeDlg owns the
// review snapshot; this dialog only presents and plays the selected evidence.
namespace
{
	static std::wstring audioReviewTime( std::uint64_t ticks )
	{
		const std::uint64_t ms = ticks / 10000;
		wchar_t text[ 64 ]{};
		swprintf_s( text, L"%02llu:%02llu:%02llu.%03llu",
			static_cast<unsigned long long>( ms / 3600000 ),
			static_cast<unsigned long long>( ms / 60000 % 60 ),
			static_cast<unsigned long long>( ms / 1000 % 60 ),
			static_cast<unsigned long long>( ms % 1000 ) );
		return text;
	}

	class AudioReviewDlg :
		public CDialogImpl<AudioReviewDlg>
	{
		const std::vector<WhisperDesktop::AudioReviewItem>& items;

		void updateSelection()
		{
			const int selected = static_cast<int>( ::SendDlgItemMessageW(
				m_hWnd, IDC_AUDIO_REVIEW_LIST, LB_GETCURSEL, 0, 0 ) );
			if( selected < 0 || static_cast<std::size_t>( selected ) >= items.size() )
			{
				::SetDlgItemTextW( m_hWnd, IDC_AUDIO_REVIEW_DETAIL, L"Select a review item." );
				::EnableWindow( GetDlgItem( IDC_AUDIO_REVIEW_PLAY_A ), FALSE );
				::EnableWindow( GetDlgItem( IDC_AUDIO_REVIEW_PLAY_B ), FALSE );
				return;
			}

			const auto& item = items[ static_cast<std::size_t>( selected ) ];
			std::wstring detail;
			detail += item.label;
			if( item.endTicks > item.beginTicks )
			{
				detail += L"\r\nTime range: ";
				detail += audioReviewTime( item.beginTicks );
				detail += L" – ";
				detail += audioReviewTime( item.endTicks );
			}
			detail += L"\r\nDecision: ";
			detail += item.decision;
			if( !item.reason.empty() )
			{
				detail += L"\r\n\r\nEvidence:\r\n";
				detail += item.reason;
			}
			if( !item.before.empty() )
			{
				detail += L"\r\n\r\nOriginal text:\r\n";
				detail += item.before;
			}
			if( !item.after.empty() )
			{
				detail += L"\r\n\r\nFresh audio decode:\r\n";
				detail += item.after;
			}
			if( item.audioBEndTicks > item.audioBBeginTicks )
			{
				detail += L"\r\n\r\nCompared audio A: ";
				detail += audioReviewTime( item.audioABeginTicks );
				detail += L" – ";
				detail += audioReviewTime( item.audioAEndTicks );
				detail += L"\r\nCompared audio B: ";
				detail += audioReviewTime( item.audioBBeginTicks );
				detail += L" – ";
				detail += audioReviewTime( item.audioBEndTicks );
			}
			else if( item.audioAPath.empty() )
			{
				detail += L"\r\n\r\nAudio preview is unavailable for this item.";
			}

			::SetDlgItemTextW( m_hWnd, IDC_AUDIO_REVIEW_DETAIL, detail.c_str() );
			::EnableWindow( GetDlgItem( IDC_AUDIO_REVIEW_PLAY_A ), !item.audioAPath.empty() );
			::EnableWindow( GetDlgItem( IDC_AUDIO_REVIEW_PLAY_B ), !item.audioBPath.empty() );
			::SetDlgItemTextW( m_hWnd, IDC_AUDIO_REVIEW_PLAY_A,
				item.kind == WhisperDesktop::AudioReviewKind::UncertainInterval
					? L"Play interval" : L"Play A" );
		}

		void stopPlayback()
		{
			PlaySoundW( nullptr, nullptr, 0 );
		}

	public:
		enum { IDD = IDD_AUDIO_REVIEW };
		explicit AudioReviewDlg( const std::vector<WhisperDesktop::AudioReviewItem>& reviewItems )
			: items( reviewItems ) { }

		BEGIN_MSG_MAP( AudioReviewDlg )
			MESSAGE_HANDLER( WM_INITDIALOG, OnInitDialog )
			COMMAND_HANDLER( IDC_AUDIO_REVIEW_LIST, LBN_SELCHANGE, OnSelection )
			COMMAND_ID_HANDLER( IDC_AUDIO_REVIEW_PLAY_A, OnPlayA )
			COMMAND_ID_HANDLER( IDC_AUDIO_REVIEW_PLAY_B, OnPlayB )
			COMMAND_ID_HANDLER( IDC_AUDIO_REVIEW_STOP, OnStop )
			COMMAND_ID_HANDLER( IDOK, OnClose )
			COMMAND_ID_HANDLER( IDCANCEL, OnClose )
			MSG_WM_CLOSE( OnWmClose )
		END_MSG_MAP()

		LRESULT OnInitDialog( UINT, WPARAM, LPARAM, BOOL& handled )
		{
			WhisperDesktop::ApplyWindows11Chrome( m_hWnd );
			handled = TRUE;
			::SetWindowTextW( m_hWnd, L"Review audio verification" );
			for( const auto& item : items )
			{
				std::wstring row = item.label;
				if( !item.decision.empty() )
				{
					row += L" — ";
					row += item.decision;
				}
				::SendDlgItemMessageW( m_hWnd, IDC_AUDIO_REVIEW_LIST, LB_ADDSTRING, 0,
					reinterpret_cast<LPARAM>( row.c_str() ) );
			}
			if( !items.empty() )
				::SendDlgItemMessageW( m_hWnd, IDC_AUDIO_REVIEW_LIST, LB_SETCURSEL, 0, 0 );
			updateSelection();
			return TRUE;
		}

		LRESULT OnSelection( WORD, WORD, HWND, BOOL& )
		{
			stopPlayback();
			updateSelection();
			return 0;
		}
		LRESULT OnPlayA( WORD, WORD, HWND, BOOL& )
		{
			const int selected = static_cast<int>( ::SendDlgItemMessageW(
				m_hWnd, IDC_AUDIO_REVIEW_LIST, LB_GETCURSEL, 0, 0 ) );
			if( selected >= 0 && static_cast<std::size_t>( selected ) < items.size() &&
				!items[ static_cast<std::size_t>( selected ) ].audioAPath.empty() )
			{
				stopPlayback();
				PlaySoundW( items[ static_cast<std::size_t>( selected ) ].audioAPath.c_str(),
					nullptr, SND_FILENAME | SND_ASYNC | SND_NODEFAULT );
			}
			return 0;
		}
		LRESULT OnPlayB( WORD, WORD, HWND, BOOL& )
		{
			const int selected = static_cast<int>( ::SendDlgItemMessageW(
				m_hWnd, IDC_AUDIO_REVIEW_LIST, LB_GETCURSEL, 0, 0 ) );
			if( selected >= 0 && static_cast<std::size_t>( selected ) < items.size() &&
				!items[ static_cast<std::size_t>( selected ) ].audioBPath.empty() )
			{
				stopPlayback();
				PlaySoundW( items[ static_cast<std::size_t>( selected ) ].audioBPath.c_str(),
					nullptr, SND_FILENAME | SND_ASYNC | SND_NODEFAULT );
			}
			return 0;
		}
		LRESULT OnStop( WORD, WORD, HWND, BOOL& )
		{
			stopPlayback();
			return 0;
		}
		LRESULT OnClose( WORD, WORD, HWND, BOOL& )
		{
			stopPlayback();
			EndDialog( IDOK );
			return 0;
		}
		void OnWmClose()
		{
			stopPlayback();
			EndDialog( IDCANCEL );
		}
	};
}
