#pragma once

#include <cstddef>
#include <limits>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace Whisper::GgufCompat
{
	// OpenAI Whisper uses 20 ms timestamp tokens and caps the first timestamp
	// at 1 second (50 tokens). Keep the older application's wider 2 s limit
	// only for GGUF files without transcribe.cpp generation metadata.
	inline int defaultMaxInitialTimestampIndex( bool transcribeCppMetadata )
	{
		return transcribeCppMetadata ? 50 : 100;
	}

	struct TensorNameAlias
	{
		std::string_view source;
		std::string_view target;
	};

	inline bool isLayerNumber( std::string_view value )
	{
		if( value.empty() )
			return false;
		for( char c : value )
			if( c < '0' || c > '9' )
				return false;
		return true;
	}

	inline std::string mapBlockTensorName( std::string_view name, std::string_view sourcePrefix,
		std::string_view targetPrefix, const TensorNameAlias* aliases, std::size_t aliasCount )
	{
		if( name.size() <= sourcePrefix.size() || name.substr( 0, sourcePrefix.size() ) != sourcePrefix )
			return {};

		const std::string_view rest = name.substr( sourcePrefix.size() );
		const std::size_t dot = rest.find( '.' );
		if( dot == std::string_view::npos )
			return {};

		const std::string_view layer = rest.substr( 0, dot );
		if( !isLayerNumber( layer ) )
			return {};

		const std::string_view suffix = rest.substr( dot + 1 );
		for( std::size_t i = 0; i < aliasCount; i++ )
		{
			if( suffix == aliases[ i ].source )
			{
				std::string result( targetPrefix );
				result.append( layer.data(), layer.size() );
				result.push_back( '.' );
				result.append( aliases[ i ].target.data(), aliases[ i ].target.size() );
				return result;
			}
		}
		return {};
	}

	// transcribe.cpp uses a compact tensor naming scheme. Convert its Whisper names
	// to the canonical names used by this application's existing DirectCompute map.
	// Unknown names (frontend tensors, auxiliary data, future metadata tensors) are
	// deliberately returned unchanged so the caller can ignore or handle them safely.
	inline std::string canonicalTensorName( std::string_view name )
	{
		static constexpr TensorNameAlias topLevel[] =
		{
			{ "enc.conv.0.weight", "encoder.conv1.weight" },
			{ "enc.conv.0.bias", "encoder.conv1.bias" },
			{ "enc.conv.1.weight", "encoder.conv2.weight" },
			{ "enc.conv.1.bias", "encoder.conv2.bias" },
			{ "enc.pos_emb.weight", "encoder.positional_embedding" },
			{ "enc.final_norm.weight", "encoder.ln_post.weight" },
			{ "enc.final_norm.bias", "encoder.ln_post.bias" },
			{ "dec.token_embd.weight", "decoder.token_embedding.weight" },
			{ "dec.pos_emb.weight", "decoder.positional_embedding" },
			{ "dec.final_norm.weight", "decoder.ln.weight" },
			{ "dec.final_norm.bias", "decoder.ln.bias" },
		};
		for( const auto& alias : topLevel )
			if( name == alias.source )
				return std::string( alias.target );

		static constexpr TensorNameAlias encoderBlocks[] =
		{
			{ "norm_attn.weight", "attn_ln.weight" },
			{ "norm_attn.bias", "attn_ln.bias" },
			{ "attn.q.weight", "attn.query.weight" },
			{ "attn.q.bias", "attn.query.bias" },
			{ "attn.k.weight", "attn.key.weight" },
			{ "attn.v.weight", "attn.value.weight" },
			{ "attn.v.bias", "attn.value.bias" },
			{ "attn.out.weight", "attn.out.weight" },
			{ "attn.out.bias", "attn.out.bias" },
			{ "norm_ffn.weight", "mlp_ln.weight" },
			{ "norm_ffn.bias", "mlp_ln.bias" },
			{ "ffn.fc1.weight", "mlp.0.weight" },
			{ "ffn.fc1.bias", "mlp.0.bias" },
			{ "ffn.fc2.weight", "mlp.2.weight" },
			{ "ffn.fc2.bias", "mlp.2.bias" },
		};
		std::string mapped = mapBlockTensorName( name, "enc.blocks.", "encoder.blocks.",
			encoderBlocks, sizeof( encoderBlocks ) / sizeof( encoderBlocks[ 0 ] ) );
		if( !mapped.empty() )
			return mapped;

		static constexpr TensorNameAlias decoderBlocks[] =
		{
			{ "norm_self.weight", "attn_ln.weight" },
			{ "norm_self.bias", "attn_ln.bias" },
			{ "self_attn.q.weight", "attn.query.weight" },
			{ "self_attn.q.bias", "attn.query.bias" },
			{ "self_attn.k.weight", "attn.key.weight" },
			{ "self_attn.v.weight", "attn.value.weight" },
			{ "self_attn.v.bias", "attn.value.bias" },
			{ "self_attn.out.weight", "attn.out.weight" },
			{ "self_attn.out.bias", "attn.out.bias" },
			{ "norm_cross.weight", "cross_attn_ln.weight" },
			{ "norm_cross.bias", "cross_attn_ln.bias" },
			{ "cross_attn.q.weight", "cross_attn.query.weight" },
			{ "cross_attn.q.bias", "cross_attn.query.bias" },
			{ "cross_attn.k.weight", "cross_attn.key.weight" },
			{ "cross_attn.v.weight", "cross_attn.value.weight" },
			{ "cross_attn.v.bias", "cross_attn.value.bias" },
			{ "cross_attn.out.weight", "cross_attn.out.weight" },
			{ "cross_attn.out.bias", "cross_attn.out.bias" },
			{ "norm_ffn.weight", "mlp_ln.weight" },
			{ "norm_ffn.bias", "mlp_ln.bias" },
			{ "ffn.fc1.weight", "mlp.0.weight" },
			{ "ffn.fc1.bias", "mlp.0.bias" },
			{ "ffn.fc2.weight", "mlp.2.weight" },
			{ "ffn.fc2.bias", "mlp.2.bias" },
		};
		mapped = mapBlockTensorName( name, "dec.blocks.", "decoder.blocks.",
			decoderBlocks, sizeof( decoderBlocks ) / sizeof( decoderBlocks[ 0 ] ) );
		if( !mapped.empty() )
			return mapped;

		return std::string( name );
	}

	// Apply the checkpoint's Whisper generation_config suppressions to decoder scores.
	// Begin-suppressions apply only to the first generated token after the prompt.
	inline void applyTokenSuppressions( std::vector<std::pair<double, int>>& scores,
		const std::vector<int>& suppressTokens, const std::vector<int>& beginSuppressTokens, bool isInitial )
	{
		auto suppress = [ & ]( const std::vector<int>& ids )
		{
			for( int id : ids )
				if( id >= 0 && (size_t)id < scores.size() )
					scores[ (size_t)id ].first = -std::numeric_limits<double>::infinity();
		};
		suppress( suppressTokens );
		if( isInitial )
			suppress( beginSuppressTokens );
	}
}
