#include "../../../headerFolder/mainHeader/Effect/EffectPlayer.h"
#include "../../../headerFolder/mainHeader/Effect/EffectTable.h" //IDから演出を引くために必要

#include <utility> //std::move（再生中の演出を一覧へ移す）を使うために必要

void EffectPlayer::Play(int effectID, const EffectContext& context) {
	//表から引く（0・見つからないIDなら何もしない。ログは表の側が出す）
	const EffectDefinition* definition = FindEffectDefinition(effectID);
	if (definition == nullptr || definition->steps.empty()) {
		return;
	}

	//再生中の演出を作り、最初のステップのコマンドを始める
	PlayingEffect playing;
	playing.definition = definition;
	playing.stepIndex = 0;
	playing.frameInStep = 0;
	playing.context = context;
	StartCurrentStep(playing);

	//一覧に足す（unique_ptr を持っているのでコピーできない。std::move で中身を移す）
	m_playing.push_back(std::move(playing));
}

void EffectPlayer::Advance(void) {
	for (PlayingEffect& playing : m_playing) {
		//動いているコマンドを全部1フレーム進める
		for (std::unique_ptr<EffectCommand>& command : playing.commands) {
			command->Update();
		}

		//終わったコマンドを一覧から消す
		//C++20の補足：std::erase_if(コンテナ, 条件) は「条件に合う要素を全部消す」を1行で書ける
		std::erase_if(playing.commands, [](const std::unique_ptr<EffectCommand>& command) {
			return command->IsFinished();
		});

		//まだステップが残っていれば、経過を進め、時間が来たら次のステップへ
		const int stepCount = static_cast<int>(playing.definition->steps.size());
		if (playing.stepIndex < stepCount) {
			playing.frameInStep++;
			if (playing.frameInStep >= GetStepLength(playing.definition->steps[playing.stepIndex])) {
				playing.stepIndex++;
				playing.frameInStep = 0;

				//次のステップがあれば、そのコマンドを始めて足す（前のステップのコマンドは動き続ける）
				if (playing.stepIndex < stepCount) {
					StartCurrentStep(playing);
				}
			}
		}
	}

	//全ステップが終わり、全コマンドが終わった演出を一覧から消す
	std::erase_if(m_playing, [](const PlayingEffect& playing) {
		return playing.stepIndex >= static_cast<int>(playing.definition->steps.size()) && playing.commands.empty();
	});
}

void EffectPlayer::DrawWorld(TemporaryMarkDrawer& markDrawer) const {
	//動いているコマンドを全部描く
	for (const PlayingEffect& playing : m_playing) {
		for (const std::unique_ptr<EffectCommand>& command : playing.commands) {
			command->DrawWorld(markDrawer);
		}
	}
}

//【第16週-M3】動いている全コマンドの画面の揺れ（マス）を足し合わせる（DrawWorld() と同じ二重のループ）
//印（ShowMarkCommand）は基底の既定で (0, 0) を返すので、足しても変わらない
Vector2 EffectPlayer::CalcCameraShakeOffsetCells(void) const {
	Vector2 total = MakeFloat2(0.0f, 0.0f);
	for (const PlayingEffect& playing : m_playing) {
		for (const std::unique_ptr<EffectCommand>& command : playing.commands) {
			const Vector2 offset = command->GetCameraShakeOffsetCells();
			total.x += offset.x; //X・Y別々に足す
			total.y += offset.y;
		}
	}
	return total;
}

void EffectPlayer::StartCurrentStep(PlayingEffect& playing) {
	//今のステップのコマンドの指定から、本物のコマンドを作って始める
	const EffectStep& step = playing.definition->steps[playing.stepIndex];
	for (const EffectCommandSpec& spec : step.commands) {
		std::unique_ptr<EffectCommand> command = CreateEffectCommand(spec);
		if (command == nullptr) {
			continue; //作れない種類（ログは CreateEffectCommand() が出す）
		}
		command->Start(playing.context);
		playing.commands.push_back(std::move(command));
	}
}

int EffectPlayer::GetStepLength(const EffectStep& step) {
	//指定があればその値
	if (step.durationFrames > 0) {
		return step.durationFrames;
	}

	//0なら、このステップで一番長いコマンドの長さ
	int longest = 0;
	for (const EffectCommandSpec& spec : step.commands) {
		if (spec.durationFrames > longest) {
			longest = spec.durationFrames;
		}
	}
	return longest;
}
