param(
    [Parameter(Mandatory = $true)]
    [string] $SourceRoot
)

$ErrorActionPreference = 'Stop'
Set-Location $SourceRoot
$nl = [string][char]10

function Replace-RegexOnce([string] $relativePath, [string] $pattern, [string] $replacement) {
    $path = Join-Path $SourceRoot $relativePath
    $content = [IO.File]::ReadAllText($path)
    $regex = [regex]::new($pattern)
    $matches = $regex.Matches($content)
    if ($matches.Count -ne 1) {
        throw "Expected exactly one match in $relativePath; found $($matches.Count)"
    }
    $content = $regex.Replace($content, $replacement, 1)
    [IO.File]::WriteAllText($path, $content, [Text.UTF8Encoding]::new($false))
}

function Replace-Once([string] $relativePath, [string] $old, [string] $new) {
    $path = Join-Path $SourceRoot $relativePath
    $content = [IO.File]::ReadAllText($path)
    $count = ([regex]::Matches($content, [regex]::Escape($old))).Count
    if ($count -ne 1) {
        throw "Expected exactly one literal match in $relativePath; found $count"
    }
    $content = $content.Replace($old, $new)
    [IO.File]::WriteAllText($path, $content, [Text.UTF8Encoding]::new($false))
}

# DTW backtrace must stop at the first token row. Continuing until frame zero
# decrements an unsigned token index below zero.
Replace-Once 'Whisper/Whisper/TokenTimestamps.dtw.cpp' 'while( it > 0 || im > 0 )' 'while( it > 0 )'

# A zero-frame tail window cannot be aligned.
$rep = '$1if( nFrames <= 0 )' + $nl + '$1    return;' + $nl + '$1const Vocabulary& vocab = model.shared->vocab;'
Replace-RegexOnce 'Whisper/Whisper/TokenTimestamps.dtw.cpp' '(?m)^([ \t]*)const Vocabulary& vocab = model\.shared->vocab;' $rep

# Reflect padding must also work when the final audio window has fewer than
# half the median-filter width frames.
$pattern = '(?m)^([ \t]*)int32_t idx = \(int32_t\)im \+ off;\r?\n\1// "reflect" padding, as in numpy\.pad\( mode = "reflect" \)\r?\n\1if\( idx < 0 \)\r?\n\1[ \t]+idx = -idx;\r?\n\1else if\( idx >= \(int32_t\)nFrames \)\r?\n\1[ \t]+idx = 2 \* \( \(int32_t\)nFrames - 1 \) - idx;\r?\n\1window\[ \(size_t\)\( off \+ half \) \] = row\[ \(size_t\)idx \* nHeads \+ ih \];'
$rep = '$1int32_t idx = (int32_t)im + off;' + $nl +
    '$1// Reflect padding, including very short clips.' + $nl +
    '$1if( nFrames <= 1 )' + $nl +
    '$1    idx = 0;' + $nl +
    '$1else' + $nl +
    '$1{' + $nl +
    '$1    const int32_t period = 2 * ( (int32_t)nFrames - 1 );' + $nl +
    '$1    idx %= period;' + $nl +
    '$1    if( idx < 0 )' + $nl +
    '$1        idx += period;' + $nl +
    '$1    if( idx >= (int32_t)nFrames )' + $nl +
    '$1        idx = period - idx;' + $nl +
    '$1}' + $nl +
    '$1window[ (size_t)( off + half ) ] = row[ (size_t)idx * nHeads + ih ];'
Replace-RegexOnce 'Whisper/Whisper/TokenTimestamps.dtw.cpp' $pattern $rep

# Allocate the score buffer before enabling capture, and always stop capture
# if the extra decoder pass throws.
$pattern = '(?m)^([ \t]*)dtwCapture\.M = M;\r?\n\1dtwCapture\.capturing = true;\r?\n\1dtwTokens = N;\r?\n\1dtwScores\.assign\( \(size_t\)N \* M \* dtwCapture\.heads\.size\(\), 0\.0f \);'
$rep = '$1dtwCapture.capturing = false;' + $nl +
    '$1dtwCapture.M = M;' + $nl +
    '$1dtwTokens = N;' + $nl +
    '$1dtwScores.assign( (size_t)N * M * dtwCapture.heads.size(), 0.0f );' + $nl +
    '$1dtwCapture.capturing = true;'
Replace-RegexOnce 'Whisper/Whisper/WhisperContext.cpp' $pattern $rep

$pattern = '(?m)^([ \t]*)context\.beginDtwWindow\( \(uint32_t\)tokens\.size\(\), \(uint32_t\)nFrames \);\r?\n\1context\.decode\( tokens\.data\(\), \(int\)tokens\.size\(\), dp, probs, threads \);\r?\n\1std::vector<float> scores;\r?\n\1context\.endDtwWindow\( scores \);'
$rep = '$1std::vector<float> scores;' + $nl +
    '$1context.beginDtwWindow( (uint32_t)tokens.size(), (uint32_t)nFrames );' + $nl +
    '$1try' + $nl +
    '$1{' + $nl +
    '$1    context.decode( tokens.data(), (int)tokens.size(), dp, probs, threads );' + $nl +
    '$1}' + $nl +
    '$1catch( ... )' + $nl +
    '$1{' + $nl +
    '$1    context.endDtwWindow( scores );' + $nl +
    '$1    throw;' + $nl +
    '$1}' + $nl +
    '$1context.endDtwWindow( scores );'
Replace-RegexOnce 'Whisper/Whisper/TokenTimestamps.dtw.cpp' $pattern $rep

# Alignment-head tables use the full decoder layer/head dimensions. The previous
# half-sized checks rejected every standard model, silently disabling DTW.
$pattern = '(?s)([ \t]*)const HeadList\* preset = nullptr;\r?\n.*?\1else\r?\n\1[ \t]+return false;'
$rep = @'
$1const HeadList* preset = nullptr;
$1if( layers == 4 && mp.n_text_state == 1280 && headsPerLayer == 20 && mp.n_mels == 128 )
$1    preset = &aheadsLargeV3Turbo();
$1else if( layers == 32 )
$1{
$1    if( mp.n_text_state != 1280 || headsPerLayer != 20 )
$1        return false;
$1    preset = ( mp.n_mels == 128 ) ? &aheadsLargeV3() : &aheadsLargeV2();
$1}
$1else if( layers == 24 )
$1{
$1    if( mp.n_text_state != 1024 || headsPerLayer != 16 )
$1        return false;
$1    preset = multilingual ? &aheadsMedium() : &aheadsMediumEn();
$1}
$1else if( layers == 12 )
$1{
$1    if( mp.n_text_state != 768 || headsPerLayer != 12 )
$1        return false;
$1    preset = multilingual ? &aheadsSmall() : &aheadsSmallEn();
$1}
$1else if( layers == 6 )
$1{
$1    if( mp.n_text_state != 512 || headsPerLayer != 8 )
$1        return false;
$1    preset = multilingual ? &aheadsBase() : &aheadsBaseEn();
$1}
$1else if( layers == 4 )
$1{
$1    if( mp.n_text_state != 384 || headsPerLayer != 6 )
$1        return false;
$1    preset = multilingual ? &aheadsTiny() : &aheadsTinyEn();
$1}
$1else
$1    return false;
'@
Replace-RegexOnce 'Whisper/Whisper/TokenTimestamps.cpp' $pattern $rep

# The DTW window controls are called by ContextImpl and the timestamp worker.
# Expose only those three internal operations; keep score capture private.
$header = 'Whisper/Whisper/WhisperContext.h'
Replace-Once $header 'void setupDtwCapture( std::vector<std::pair<uint32_t, uint32_t>>&& heads );' ''
Replace-Once $header 'void beginDtwWindow( uint32_t N, uint32_t M );' ''
Replace-Once $header 'void endDtwWindow( std::vector<float>& scores );' ''
Replace-Once $header 'struct sLayerDecParams;' ''
$pattern = '(?m)^([ \t]*)void captureDtwScores\( const Tensor& KQ, const sLayerDecParams& ldp, size_t il \);'
$rep = '$1struct sLayerDecParams;' + $nl + '$1void captureDtwScores( const Tensor& KQ, const sLayerDecParams& ldp, size_t il );'
Replace-RegexOnce $header $pattern $rep
$pattern = '(?m)^([ \t]*)public:\r?\n#if BUILD_BOTH_VERSIONS'
$rep = '$1public:' + $nl +
    '$1    // DTW window controls used by the transcription context.' + $nl +
    '$1    void setupDtwCapture( std::vector<std::pair<uint32_t, uint32_t>>&& heads );' + $nl +
    '$1    void beginDtwWindow( uint32_t N, uint32_t M );' + $nl +
    '$1    void endDtwWindow( std::vector<float>& scores );' + $nl +
    '#if BUILD_BOTH_VERSIONS'
Replace-RegexOnce $header $pattern $rep

# D3D11 buffer ByteWidth is UINT; guard the multiplication and keep its type exact.
$pattern = '(?m)^([ \t]*)if\( count > capacityElements \)\r?\n\1\{\r?\n\1[ \t]*buffer = nullptr;\r?\n\1[ \t]*CD3D11_BUFFER_DESC desc\{ \(size_t\)count \* 4, 0, D3D11_USAGE_STAGING, D3D11_CPU_ACCESS_READ \};'
$rep = '$1if( count > UINT_MAX / 4u )' + $nl +
    '$1    throw DISP_E_OVERFLOW;' + $nl +
    '$1if( count > capacityElements )' + $nl +
    '$1{' + $nl +
    '$1    buffer = nullptr;' + $nl +
    '$1    CD3D11_BUFFER_DESC desc{ count * 4u, 0, D3D11_USAGE_STAGING, D3D11_CPU_ACCESS_READ };'
Replace-RegexOnce 'Whisper/Whisper/DtwStaging.cpp' $pattern $rep

Replace-Once 'Whisper/Whisper/WhisperContext.cpp' 'const uint32_t strideToken = ldp.M * heads;' 'const size_t strideToken = (size_t)ldp.M * heads;'

# The staging buffer is system memory, not local video memory.
Replace-Once 'Whisper/Whisper/WhisperContext.cpp' 'res = _mm_insert_epi64( res, (int64_t)dtwStaging.getMemoryUse(), 1 );' 'res = _mm_add_epi64( res, _mm_cvtsi64_si128( (int64_t)dtwStaging.getMemoryUse() ) );'

# D3D11_BOX.right is an exclusive end coordinate, not the requested width.
Replace-Once 'Whisper/Whisper/DtwStaging.cpp' '(int)( count * 4 )' '(int)( ( offsetElements + count ) * 4 )'

# Guard dimension multiplication before it can overflow on a corrupt model.
$pattern = '(?m)^([ \t]*)const size_t totalElts = \(size_t\)\(uint32_t\)ne\[ 0 \] \* \(uint32_t\)ne\[ 1 \] \* \(uint32_t\)ne\[ 2 \];\r?\n\1if\( totalElts \* cbElement > UINT_MAX \)\r?\n\1[ \t]+return DISP_E_OVERFLOW;'
$rep = '$1if( ne[ 0 ] <= 0 )' + $nl +
    '$1    return E_INVALIDARG;' + $nl +
    '$1size_t totalElts = (uint32_t)ne[ 0 ];' + $nl +
    '$1for( size_t i = 1; i < 3; i++ )' + $nl +
    '$1{' + $nl +
    '$1    const size_t dim = (uint32_t)ne[ i ];' + $nl +
    '$1    if( 0 == dim || totalElts > UINT_MAX / dim )' + $nl +
    '$1        return DISP_E_OVERFLOW;' + $nl +
    '$1    totalElts *= dim;' + $nl +
    '$1}' + $nl +
    '$1if( 0 == cbElement || totalElts > UINT_MAX / cbElement )' + $nl +
    '$1    return DISP_E_OVERFLOW;'
Replace-RegexOnce 'Whisper/CPU/HybridLoader.cpp' $pattern $rep

# Keep the C# interop struct stride identical to the extended native sToken.
$pattern = '(?m)^([ \t]*)readonly eTokenFlags flags;\r?\n\1/// <summary>True if the token flags has the specified bit set</summary>'
$rep = '$1readonly eTokenFlags flags;' + $nl +
    '$1/// <summary>DTW-aligned approximate midpoint of this token.</summary>' + $nl +
    '$1public readonly TimeSpan timeDtw;' + $nl +
    '$1/// <summary>True if the token flags has the specified bit set</summary>'
Replace-RegexOnce 'WhisperNet/Internal/iTranscribeResult.cs' $pattern $rep
Replace-RegexOnce 'WhisperPS/Internal/iTranscribeResult.cs' $pattern $rep

# Catch allocation failure in the optional DTW pass instead of crashing.
$path = Join-Path $SourceRoot 'Whisper/Whisper/TokenTimestamps.dtw.cpp'
$content = [IO.File]::ReadAllText($path)
$content = $content.Replace('#include <limits>', '#include <limits>' + $nl + '#include <new>')
[IO.File]::WriteAllText($path, $content, [Text.UTF8Encoding]::new($false))
$pattern = '(?m)^([ \t]*)catch\( HRESULT hr \)\r?\n\1\{\r?\n\1[ \t]*logWarning\( u8"%s: the alignment decode failed with HRESULT 0x%08X, skipping DTW timestamps", __func__, \(unsigned\)hr \);\r?\n\1\}'
$rep = '$1catch( HRESULT hr )' + $nl +
    '$1{' + $nl +
    '$1    logWarning( u8"%s: the alignment decode failed with HRESULT 0x%08X, skipping DTW timestamps", __func__, (unsigned)hr );' + $nl +
    '$1}' + $nl +
    '$1catch( const std::bad_alloc& )' + $nl +
    '$1{' + $nl +
    '$1    logWarning( u8"%s: insufficient memory for DTW timestamps, skipping the optional alignment", __func__ );' + $nl +
    '$1}'
Replace-RegexOnce 'Whisper/Whisper/TokenTimestamps.dtw.cpp' $pattern $rep

# Keep old saved WebVTT selection index stable; add word-level SRT after WebVTT.
$ui = 'Examples/WhisperDesktop/TranscribeDlg.cpp'
$pattern = '(?m)^([ \t]*)transcribeOutFormat\.AddString\( L"SubRip subtitles, word level" \);\r?\n\1transcribeOutFormat\.AddString\( L"WebVTT subtitles" \);'
$rep = '$1transcribeOutFormat.AddString( L"WebVTT subtitles" );' + $nl +
    '$1transcribeOutFormat.AddString( L"SubRip subtitles, word level" );'
Replace-RegexOnce $ui $pattern $rep

$pattern = '(?m)^([ \t]*)SubRip = 3,\r?\n\1SubRipWords = 4,\r?\n\1WebVTT = 5,'
$rep = '$1SubRip = 3,' + $nl + '$1WebVTT = 4,' + $nl + '$1SubRipWords = 5,'
Replace-RegexOnce $ui $pattern $rep

$old = 'static const LPCTSTR outputFilters = L"Text files (*.txt)\0*.txt\0Text with timestamps (*.txt)\0*.txt\0SubRip subtitles (*.srt)\0*.srt\0SubRip subtitles, word level (*.srt)\0*.srt\0WebVTT subtitles (*.vtt)\0*.vtt\0\0";'
$new = 'static const LPCTSTR outputFilters = L"Text files (*.txt)\0*.txt\0Text with timestamps (*.txt)\0*.txt\0SubRip subtitles (*.srt)\0*.srt\0WebVTT subtitles (*.vtt)\0*.vtt\0SubRip subtitles, word level (*.srt)\0*.srt\0\0";'
Replace-Once $ui $old $new
Replace-Once $ui 'L".txt", L".txt", L".srt", L".srt", L".vtt"' 'L".txt", L".txt", L".srt", L".vtt", L".srt"'

# DTW is unavailable in runStreamed(). Use the full-buffer API only for this
# experimental output; other formats keep their streaming path.
$pattern = '(?m)^([ \t]*)CComPtr<iAudioReader> reader;\r?\n\r?\n\1CHECK_EX\( appState\.mediaFoundation->openAudioFile\( transcribeArgs\.pathMedia, false, &reader \) \);\r?\n\r?\n\1const eOutputFormat format = transcribeArgs\.format;'
$rep = '$1const eOutputFormat format = transcribeArgs.format;' + $nl +
    '$1CComPtr<iAudioReader> reader;' + $nl +
    '$1CComPtr<iAudioBuffer> fullBuffer;' + $nl + $nl +
    '$1CHECK_EX( appState.mediaFoundation->openAudioFile( transcribeArgs.pathMedia, false, &reader ) );' + $nl +
    '$1if( format == eOutputFormat::SubRipWords )' + $nl +
    '$1    CHECK_EX( appState.mediaFoundation->loadAudioFile( transcribeArgs.pathMedia, false, &fullBuffer ) );'
Replace-RegexOnce $ui $pattern $rep

$pattern = '(?m)^([ \t]*)CHECK_EX\( context->runStreamed\( fullParams, progressSink, reader \) \);'
$rep = '$1if( format == eOutputFormat::SubRipWords )' + $nl +
    '$1{' + $nl +
    '$1    CHECK_EX( context->runFull( fullParams, fullBuffer ) );' + $nl +
    '$1}' + $nl +
    '$1else' + $nl +
    '$1{' + $nl +
    '$1    CHECK_EX( context->runStreamed( fullParams, progressSink, reader ) );' + $nl +
    '$1}'
Replace-RegexOnce $ui $pattern $rep
Replace-Once $ui 'const size_t length, const sToken* const tokens, CAtlFile& file' 'const size_t length, const Whisper::sToken* const tokens, CAtlFile& file'

Write-Host 'Applied validated source corrections for DTW, word-level SRT, interop, and loader safety.'
